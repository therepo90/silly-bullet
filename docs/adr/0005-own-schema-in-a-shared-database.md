# 0005. Own schema in a shared database

- Status: Accepted
- Date: 2026-12-18

## Context

In production the server uses the owner's shared Postgres and its default database `postgres`; the owner does not want
to create databases by hand. Other projects may keep tables there with common names such as `users`.

## Decision

On start the server creates the schema `DATABASE_SCHEMA` (default `silly_bullet`) and its tables inside it. Its
connections have only that schema on the search path, so no query can reach a table of another project.

## Consequences

- No manual step before the first deployment.
- The database user must be allowed to create a schema.
- In Adminer or psql the tables are found under the schema `silly_bullet`.
