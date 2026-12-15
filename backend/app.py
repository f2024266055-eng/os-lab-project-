import json
import os
import subprocess
from flask import Flask, jsonify, request
from flask_cors import CORS
import mysql.connector
from mysql.connector import Error

from replacement_engine import parse_reference_string, simulate_replacement

app = Flask(__name__)
CORS(app)

DB_CONFIG = {
    "host": os.environ.get("MYSQL_HOST", "localhost"),
    "port": int(os.environ.get("MYSQL_PORT", "3306")),
    "user": os.environ.get("MYSQL_USER", "root"),
    "password": os.environ.get("MYSQL_PASSWORD", ""),
    "database": os.environ.get("MYSQL_DATABASE", "memlab_db"),
}

# Optional path to a compiled C/C++ replacement binary if one exists
C_REPLACEMENT_BIN = os.environ.get("C_REPLACEMENT_BIN", "")


def get_db_connection():
    return mysql.connector.connect(**DB_CONFIG)


def run_c_binary_if_configured(pages, frame_count, algorithm):
    """Calls external C/C++ binary if C_REPLACEMENT_BIN is set and returns parsed JSON, else None."""
    if not C_REPLACEMENT_BIN or not os.path.isfile(C_REPLACEMENT_BIN):
        return None

    payload = json.dumps({
        "module": "replacement",
        "algorithm": algorithm,
        "frames": frame_count,
        "reference_string": pages,
    })
    proc = subprocess.run(
        [C_REPLACEMENT_BIN],
        input=payload,
        text=True,
        capture_output=True,
        timeout=5,
        check=True,
    )
    return json.loads(proc.stdout)


@app.route("/api/health", methods=["GET"])
def health():
    return jsonify({"status": "ok"}), 200


@app.route("/api/simulate/replacement", methods=["POST"])
def simulate_replacement_endpoint():
    data = request.get_json(silent=True) or {}
    raw_ref = data.get("reference_string")
    frame_count = data.get("frame_count")
    algorithm = data.get("algorithm")
    user_id = data.get("user_id", 1)
    trace_id = data.get("trace_id")
    save_run = bool(data.get("save_run", True))

    try:
        pages = parse_reference_string(raw_ref)
        c_result = run_c_binary_if_configured(pages, frame_count, algorithm)
        result = c_result if c_result is not None else simulate_replacement(pages, frame_count, algorithm)
    except subprocess.TimeoutExpired:
        return jsonify({"error": "Replacement engine timed out."}), 504
    except Exception as exc:
        return jsonify({"error": str(exc)}), 400

    saved_run_id = None
    if save_run:
        conn = None
        cursor = None
        try:
            conn = get_db_connection()
            cursor = conn.cursor()
            ref_str_formatted = ", ".join(str(p) for p in result["reference_string"])
            cursor.execute(
                """
                INSERT INTO simulation_runs (
                    user_id, trace_id, algorithm, frame_count,
                    reference_string, page_faults, page_hits, hit_ratio, snapshots_json
                )
                VALUES (%s, %s, %s, %s, %s, %s, %s, %s, %s)
                """,
                (
                    user_id,
                    trace_id,
                    result["algorithm"],
                    result["frame_count"],
                    ref_str_formatted,
                    result["page_faults"],
                    result["page_hits"],
                    result["hit_ratio"],
                    json.dumps(result["snapshots"]),
                ),
            )
            conn.commit()
            saved_run_id = cursor.lastrowid
        except Error as db_err:
            return jsonify({"error": f"Database error: {db_err}"}), 500
        finally:
            if cursor:
                cursor.close()
            if conn and conn.is_connected():
                conn.close()

    response_payload = dict(result)
    if saved_run_id is not None:
        response_payload["run_id"] = saved_run_id
    return jsonify(response_payload), 200


@app.route("/api/traces", methods=["POST"])
def create_trace():
    data = request.get_json(silent=True) or {}
    user_id = data.get("user_id", 1)
    title = (data.get("title") or "").strip()
    raw_ref = data.get("reference_string")

    if not title:
        return jsonify({"error": "title is required."}), 400

    try:
        pages = parse_reference_string(raw_ref)
    except ValueError as exc:
        return jsonify({"error": str(exc)}), 400

    formatted_ref = ", ".join(str(p) for p in pages)
    conn = None
    cursor = None
    try:
        conn = get_db_connection()
        cursor = conn.cursor(dictionary=True)
        cursor.execute(
            "INSERT INTO saved_traces (user_id, title, reference_string) VALUES (%s, %s, %s)",
            (user_id, title, formatted_ref),
        )
        conn.commit()
        new_id = cursor.lastrowid
        cursor.execute("SELECT * FROM saved_traces WHERE id = %s", (new_id,))
        row = cursor.fetchone()
        return jsonify(row), 201
    except Error as db_err:
        return jsonify({"error": f"Database error: {db_err}"}), 500
    finally:
        if cursor:
            cursor.close()
        if conn and conn.is_connected():
            conn.close()


@app.route("/api/traces", methods=["GET"])
def list_traces():
    user_id = request.args.get("user_id", type=int)
    conn = None
    cursor = None
    try:
        conn = get_db_connection()
        cursor = conn.cursor(dictionary=True)
        if user_id is not None:
            cursor.execute(
                "SELECT * FROM saved_traces WHERE user_id = %s ORDER BY created_at DESC",
                (user_id,),
            )
        else:
            cursor.execute("SELECT * FROM saved_traces ORDER BY created_at DESC")
        rows = cursor.fetchall()
        return jsonify({"traces": rows}), 200
    except Error as db_err:
        return jsonify({"error": f"Database error: {db_err}"}), 500
    finally:
        if cursor:
            cursor.close()
        if conn and conn.is_connected():
            conn.close()


@app.route("/api/traces/<int:trace_id>", methods=["GET"])
def get_trace(trace_id: int):
    conn = None
    cursor = None
    try:
        conn = get_db_connection()
        cursor = conn.cursor(dictionary=True)
        cursor.execute("SELECT * FROM saved_traces WHERE id = %s", (trace_id,))
        row = cursor.fetchone()
        if not row:
            return jsonify({"error": "Trace not found."}), 404
        return jsonify(row), 200
    except Error as db_err:
        return jsonify({"error": f"Database error: {db_err}"}), 500
    finally:
        if cursor:
            cursor.close()
        if conn and conn.is_connected():
            conn.close()


@app.route("/api/traces/<int:trace_id>", methods=["PUT", "PATCH"])
def update_trace(trace_id: int):
    data = request.get_json(silent=True) or {}
    conn = None
    cursor = None
    try:
        conn = get_db_connection()
        cursor = conn.cursor(dictionary=True)
        cursor.execute("SELECT * FROM saved_traces WHERE id = %s", (trace_id,))
        existing = cursor.fetchone()
        if not existing:
            return jsonify({"error": "Trace not found."}), 404

        new_title = data.get("title", existing["title"]).strip()
        if not new_title:
            return jsonify({"error": "title cannot be empty."}), 400

        if "reference_string" in data:
            try:
                pages = parse_reference_string(data["reference_string"])
            except ValueError as exc:
                return jsonify({"error": str(exc)}), 400
            new_ref = ", ".join(str(p) for p in pages)
        else:
            new_ref = existing["reference_string"]

        cursor.execute(
            "UPDATE saved_traces SET title = %s, reference_string = %s WHERE id = %s",
            (new_title, new_ref, trace_id),
        )
        conn.commit()
        cursor.execute("SELECT * FROM saved_traces WHERE id = %s", (trace_id,))
        return jsonify(cursor.fetchone()), 200
    except Error as db_err:
        return jsonify({"error": f"Database error: {db_err}"}), 500
    finally:
        if cursor:
            cursor.close()
        if conn and conn.is_connected():
            conn.close()


@app.route("/api/traces/<int:trace_id>", methods=["DELETE"])
def delete_trace(trace_id: int):
    conn = None
    cursor = None
    try:
        conn = get_db_connection()
        cursor = conn.cursor()
        cursor.execute("DELETE FROM saved_traces WHERE id = %s", (trace_id,))
        conn.commit()
        if cursor.rowcount == 0:
            return jsonify({"error": "Trace not found."}), 404
        return jsonify({"deleted": True, "id": trace_id}), 200
    except Error as db_err:
        return jsonify({"error": f"Database error: {db_err}"}), 500
    finally:
        if cursor:
            cursor.close()
        if conn and conn.is_connected():
            conn.close()


@app.route("/api/simulations", methods=["GET"])
def list_simulations():
    user_id = request.args.get("user_id", type=int)
    conn = None
    cursor = None
    try:
        conn = get_db_connection()
        cursor = conn.cursor(dictionary=True)
        if user_id is not None:
            cursor.execute(
                "SELECT * FROM simulation_runs WHERE user_id = %s ORDER BY created_at DESC",
                (user_id,),
            )
        else:
            cursor.execute("SELECT * FROM simulation_runs ORDER BY created_at DESC")
        rows = cursor.fetchall()
        for r in rows:
            if isinstance(r.get("snapshots_json"), str):
                r["snapshots"] = json.loads(r.pop("snapshots_json"))
            r["hit_ratio"] = float(r["hit_ratio"])
        return jsonify({"simulations": rows}), 200
    except Error as db_err:
        return jsonify({"error": f"Database error: {db_err}"}), 500
    finally:
        if cursor:
            cursor.close()
        if conn and conn.is_connected():
            conn.close()


if __name__ == "__main__":
    app.run(host="0.0.0.0", port=5000, debug=True)
