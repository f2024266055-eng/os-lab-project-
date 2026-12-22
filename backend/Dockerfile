FROM python:3.12-slim AS core
RUN apt-get update && apt-get install -y --no-install-recommends gcc g++ make \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /build
COPY core/ ./
RUN make

FROM python:3.12-slim
WORKDIR /app
COPY backend/requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt \
    && groupadd --system memlab && useradd --system --gid memlab memlab
COPY --from=core /build/build/memlab /usr/local/bin/memlab
COPY backend/app.py backend/replacement_engine.py ./
ENV C_REPLACEMENT_BIN=/usr/local/bin/memlab
USER memlab
EXPOSE 5000
CMD ["sh", "-c", "export MEMLAB_SECRET_KEY=\"${MEMLAB_SECRET_KEY:-$(python -c 'import secrets; print(secrets.token_hex(32))')}\"; exec gunicorn --workers 2 --bind 0.0.0.0:5000 app:app"]
