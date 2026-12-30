import json
import os
import subprocess
from contextlib import contextmanager

import mysql.connector
from flask import Flask, jsonify, request, session
from mysql.connector import Error, IntegrityError
from werkzeug.security import check_password_hash, generate_password_hash

from replacement_engine import parse_reference_string, simulate_replacement

app = Flask(__name__)
app.config.update(
    SECRET_KEY=os.environ.get("MEMLAB_SECRET_KEY"),
    MAX_CONTENT_LENGTH=64 * 1024,
    SESSION_COOKIE_HTTPONLY=True,
    SESSION_COOKIE_SAMESITE="Lax",
    SESSION_COOKIE_SECURE=os.environ.get("MEMLAB_COOKIE_SECURE") == "1",
)

DB_CONFIG = {
    "host": os.environ.get("MYSQL_HOST", "localhost"),
    "port": int(os.environ.get("MYSQL_PORT", "3306")),
    "user": os.environ.get("MYSQL_USER", "root"),
    "password": os.environ.get("MYSQL_PASSWORD", ""),
    "database": os.environ.get("MYSQL_DATABASE", "memlab_db"),
}
C_REPLACEMENT_BIN = os.environ.get("C_REPLACEMENT_BIN")


@contextmanager
def database():
    with mysql.connector.connect(**DB_CONFIG) as connection:
        with connection.cursor(dictionary=True) as cursor:
            yield cursor
        connection.commit()


def error(message, status):
    return jsonify(error=message), status


@app.errorhandler(Error)
def database_error(exc):
    app.logger.error("MySQL operation failed", exc_info=exc)
    return error("Database operation failed.", 500)


def json_body():
    payload = request.get_json(silent=True)
    if not isinstance(payload, dict):
        raise ValueError("Send a JSON object.")
    return payload


def credentials(data):
    email = data.get("email")
    password = data.get("password")
    if not isinstance(email, str) or not isinstance(password, str):
        raise ValueError("Email and password are required.")
    email = email.strip().lower()
    if not 3 <= len(email) <= 120 or email.count("@") != 1 or any(c.isspace() for c in email):
        raise ValueError("Enter a valid email address up to 120 characters.")
    if not all(email.split("@")) or not 6 <= len(password) <= 256:
        raise ValueError("Enter a valid email and a password of 6 to 256 characters.")
    return email, password


@app.post("/api/auth/register")
def register():
    if not app.secret_key:
        return error("Account sessions are unavailable.", 503)
    try:
        data = json_body()
        email, password = credentials(data)
        name = data.get("name")
        if not isinstance(name, str) or not 1 <= len(name.strip()) <= 60:
            raise ValueError("Name must contain 1 to 60 characters.")
        name = name.strip()
    except ValueError as exc:
        return error(str(exc), 400)

    password_hash = generate_password_hash(password)
    try:
        with database() as cursor:
            cursor.execute(
                "INSERT INTO users (username, email, password_hash) VALUES (%s, %s, %s)",
                (name, email, password_hash),
            )
            user_id = cursor.lastrowid
    except IntegrityError as exc:
        if exc.errno == 1062:
            return error("That name or email is already registered.", 409)
        raise
    return sign_in(user_id, name, email), 201


def sign_in(user_id, name, email):
    session.clear()
    session["user_id"] = user_id
    return jsonify(user={"id": user_id, "name": name, "email": email})


@app.post("/api/auth/login")
def login():
    if not app.secret_key:
        return error("Account sessions are unavailable.", 503)
    try:
        email, password = credentials(json_body())
    except ValueError as exc:
        return error(str(exc), 400)
    with database() as cursor:
        cursor.execute("SELECT id, username, email, password_hash FROM users WHERE email = %s", (email,))
        user = cursor.fetchone()
    if not user or not check_password_hash(user["password_hash"], password):
        return error("Invalid email or password.", 401)
    return sign_in(user["id"], user["username"], user["email"])


@app.get("/api/auth/session")
def current_session():
    user_id = session.get("user_id")
    if user_id is None:
        return error("Sign in to continue.", 401)
    with database() as cursor:
        cursor.execute("SELECT id, username AS name, email FROM users WHERE id = %s", (user_id,))
        user = cursor.fetchone()
    if user is None:
        session.clear()
        return error("Sign in to continue.", 401)
    return jsonify(user=user)


@app.post("/api/auth/logout")
def logout():
    if session.get("user_id") is not None:
        session.clear()
    return "", 204


@app.get("/api/health")
def health():
    return jsonify(status="ok")


def run_core(payload):
    process = subprocess.run(
        [C_REPLACEMENT_BIN],
        input=json.dumps(payload),
        text=True,
        capture_output=True,
        timeout=5,
    )
    if process.returncode not in (0, 1):
        raise RuntimeError("C++ core failed.")
    result = json.loads(process.stdout)
    if process.returncode == 1:
        raise ValueError(result["error"]["message"])
    return result


def run_c_binary(pages, frame_count, algorithm):
    if not C_REPLACEMENT_BIN:
        return simulate_replacement(pages, frame_count, algorithm)
    result = run_core({
        "op": "replace", "algorithm": algorithm.lower(),
        "frames": frame_count, "reference": pages,
    })
    summary = result["summary"]
    return {
        "algorithm": result["algorithm"].upper(),
        "frame_count": frame_count,
        "reference_string": pages,
        "page_faults": summary["faults"],
        "page_hits": summary["hits"],
        "hit_ratio": summary["hit_ratio"],
        "snapshots": result["steps"],
    }


@app.post("/api/simulate/allocation")
@app.post("/api/simulate/paging")
def simulate_core_module():
    if not C_REPLACEMENT_BIN:
        return error("The compiled simulation core is unavailable.", 503)
    operation = "alloc" if request.path.endswith("/allocation") else "paging"
    try:
        return jsonify(run_core({**json_body(), "op": operation}))
    except subprocess.TimeoutExpired:
        return error("Simulation timed out.", 504)
    except (json.JSONDecodeError, RuntimeError, OSError, KeyError):
        app.logger.exception("Simulation core failed")
        return error("Simulation engine failed.", 502)
    except ValueError as exc:
        return error(str(exc), 400)


@app.post("/api/simulate/replacement")
def replacement():
    try:
        data = json_body()
        pages = parse_reference_string(data.get("reference_string"))
        frame_count = data.get("frame_count")
        if type(frame_count) is not int or not 1 <= frame_count <= 64:
            raise ValueError("frame_count must be an integer between 1 and 64.")
        algorithm = data.get("algorithm")
        if not isinstance(algorithm, str) or algorithm.strip().upper() not in {"FIFO", "LRU", "OPTIMAL", "CLOCK"}:
            raise ValueError("algorithm must be FIFO, LRU, OPTIMAL, or CLOCK.")
        save_run = data.get("save_run", True)
        if not isinstance(save_run, bool):
            raise ValueError("save_run must be a boolean.")
        trace_id = data.get("trace_id")
        if trace_id is not None and (type(trace_id) is not int or trace_id < 1):
            raise ValueError("trace_id must be a positive integer.")
        formatted = ", ".join(map(str, pages))
        if any(page > 9999 for page in pages) or len(pages) > 1000:
            raise ValueError("Use up to 1,000 page numbers from 0 to 9,999.")
        if save_run and len(formatted) > 1000:
            raise ValueError("Saved reference strings are limited to 1,000 characters.")
    except ValueError as exc:
        return error(str(exc), 400)

    user_id = session.get("user_id")
    if save_run and user_id is None:
        return error("Sign in to save a simulation.", 401)
    try:
        result = run_c_binary(pages, frame_count, algorithm.strip())
    except subprocess.TimeoutExpired:
        return error("Replacement engine timed out.", 504)
    except (json.JSONDecodeError, RuntimeError, OSError, KeyError):
        app.logger.exception("Replacement core failed")
        return error("Replacement engine failed.", 502)
    except ValueError as exc:
        return error(str(exc), 400)

    if save_run:
        with database() as cursor:
            if trace_id is not None and lookup_trace(cursor, trace_id, user_id) is None:
                return error("Trace not found.", 404)
            cursor.execute(
                """
                INSERT INTO simulation_runs
                    (user_id, trace_id, algorithm, frame_count, reference_string,
                     page_faults, page_hits, hit_ratio, snapshots_json)
                VALUES (%s, %s, %s, %s, %s, %s, %s, %s, %s)
                """,
                (user_id, trace_id, result["algorithm"], frame_count, formatted,
                 result["page_faults"], result["page_hits"], result["hit_ratio"],
                 json.dumps(result["snapshots"])),
            )
            result["run_id"] = cursor.lastrowid
    return jsonify(result)


def trace_fields(data):
    title = data.get("title")
    if not isinstance(title, str) or not 1 <= len(title.strip()) <= 120:
        raise ValueError("Title must contain 1 to 120 characters.")
    pages = parse_reference_string(data.get("reference_string"))
    reference = ", ".join(map(str, pages))
    if len(reference) > 1000 or any(page > 9999 for page in pages):
        raise ValueError("Use page numbers from 0 to 9,999 and at most 1,000 characters.")
    return title.strip(), reference


def lookup_trace(cursor, trace_id, user_id):
    cursor.execute("SELECT * FROM saved_traces WHERE id = %s AND user_id = %s", (trace_id, user_id))
    return cursor.fetchone()


@app.route("/api/traces", methods=["GET", "POST"])
def traces():
    user_id = session.get("user_id")
    if user_id is None:
        return error("Sign in to manage saved traces.", 401)
    if request.method == "GET":
        with database() as cursor:
            cursor.execute(
                "SELECT * FROM saved_traces WHERE user_id = %s ORDER BY created_at DESC, id DESC",
                (user_id,),
            )
            return jsonify(traces=cursor.fetchall())

    try:
        title, reference = trace_fields(json_body())
    except ValueError as exc:
        return error(str(exc), 400)
    with database() as cursor:
        cursor.execute(
            "INSERT INTO saved_traces (user_id, title, reference_string) VALUES (%s, %s, %s)",
            (user_id, title, reference),
        )
        return jsonify(lookup_trace(cursor, cursor.lastrowid, user_id)), 201


@app.route("/api/traces/<int:trace_id>", methods=["GET", "PUT", "PATCH", "DELETE"])
def trace(trace_id):
    user_id = session.get("user_id")
    if user_id is None:
        return error("Sign in to manage saved traces.", 401)
    with database() as cursor:
        if request.method == "DELETE":
            cursor.execute("DELETE FROM saved_traces WHERE id = %s AND user_id = %s", (trace_id, user_id))
            if not cursor.rowcount:
                return error("Trace not found.", 404)
            return jsonify(deleted=True, id=trace_id)

        existing = lookup_trace(cursor, trace_id, user_id)
        if existing is None:
            return error("Trace not found.", 404)
        if request.method == "GET":
            return jsonify(existing)
        try:
            title, reference = trace_fields({**existing, **json_body()})
        except ValueError as exc:
            return error(str(exc), 400)
        cursor.execute(
            "UPDATE saved_traces SET title = %s, reference_string = %s WHERE id = %s AND user_id = %s",
            (title, reference, trace_id, user_id),
        )
        updated = lookup_trace(cursor, trace_id, user_id)
        if updated is None:
            return error("Trace not found.", 404)
        return jsonify(updated)


@app.get("/api/simulations")
def list_simulations():
    user_id = session.get("user_id")
    if user_id is None:
        return error("Sign in to view simulation history.", 401)
    with database() as cursor:
        cursor.execute(
            "SELECT * FROM simulation_runs WHERE user_id = %s ORDER BY created_at DESC, id DESC",
            (user_id,),
        )
        rows = cursor.fetchall()
    for row in rows:
        row["snapshots"] = json.loads(row.pop("snapshots_json"))
        row["hit_ratio"] = float(row["hit_ratio"])
    return jsonify(simulations=rows)


if __name__ == "__main__":
    app.run(host="0.0.0.0", port=5000)
