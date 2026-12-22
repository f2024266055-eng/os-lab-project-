FROM mysql:8.4
COPY db/migrations/001_init_schema.sql /docker-entrypoint-initdb.d/01-schema.sql
COPY db/seeds/001_seed_data.sql /docker-entrypoint-initdb.d/02-seed.sql
