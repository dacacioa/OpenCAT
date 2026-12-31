# ADR 0001: Project License

- Status: Accepted for initial project files
- Date: 2026-12-31

## Context

OpenCAT is intended to be publicly distributed as source and prebuilt embedded firmware. Contributors need a clear license for redistribution, modification, and patent rights. The initial framework and likely Espressif dependencies are permissively licensed, but future dependencies require per-version review.

## Decision

Use Apache-2.0 for OpenCAT-authored project files. Preserve third-party license notices and record each dependency's license before adding it. Do not claim that the project license relicenses dependencies.

## Consequences

The project permits broad reuse and includes an express patent grant. Contributors and redistributors must retain license and attribution notices as required. This decision does not constitute a complete license audit of dependencies not yet added.
