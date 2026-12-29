#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

if [[ ! -f .env.codespaces ]]; then
  umask 077
  {
    printf 'MEMLAB_DB_PASSWORD=%s\n' "$(openssl rand -hex 24)"
    printf 'MEMLAB_SECRET_KEY=%s\n' "$(openssl rand -hex 32)"
    printf 'MEMLAB_COOKIE_SECURE=1\n'
  } > .env.codespaces
fi

docker compose --env-file .env.codespaces up --build --wait --wait-timeout 180
curl --fail --retry 8 --retry-all-errors --retry-delay 1 http://127.0.0.1:8080/api/health
