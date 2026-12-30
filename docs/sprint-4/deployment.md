# MemLab deployment

## GitHub Codespaces demo

Create a Codespace from the MemLab branch. The dev container starts a Docker daemon and launches the frontend, Flask with the compiled C++ core, and MySQL. The startup script generates a database password and session signing key in a git-ignored file. It forwards web port 8080.

In the Ports panel, set port 8080 to Public to share the demo URL. Keep the database and backend ports private. Start the Codespace before the demo if it has stopped. The forwarded URL is unavailable while the Codespace is stopped.

## Continuously running Linux host

Use a Linux host with Docker and Docker Compose that supports `!reset` overrides. Point a public DNS name at the host and allow inbound TCP on 80 and 443. Copy `deploy/production.env.example` to `.env.production`. Set the hostname and independently generated database password and session signing key, and restrict permissions on that file to the account that runs Compose.

```sh
docker compose --env-file .env.production -f docker-compose.yml -f docker-compose.production.yml up --build --wait
```

Caddy serves HTTPS and redirects HTTP. The Flask backend and MySQL stay on the Compose network. Back up the MySQL volume before moving or recreating the stack. The MySQL container reads its initialization password only when it creates a new database volume.

## Verify a deployed instance

Open the public URL and try account creation and Saved Traces with a test account. Run `python3 tests/stack_smoke.py https://<your-host>` against a disposable verification stack. The smoke test creates accounts and simulation records in the target database.

[Docker Compose production guidance](https://docs.docker.com/compose/how-tos/production/) · [GitHub Codespaces port forwarding](https://docs.github.com/en/codespaces/developing-in-a-codespace/forwarding-ports-in-your-codespace) · [Caddy automatic HTTPS](https://caddyserver.com/docs/automatic-https)
