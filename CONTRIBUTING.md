# Contributing to OpenCAT

Contributions must use English in code, comments, docs, tests, logs, and commit messages. Read `AGENTS.md`, `docs/PROJECT_SPEC.md`, and the hardware safety guide before changing firmware.

Keep changes focused. Add deterministic host tests for portable behavior and report actual build/test commands and results. Do not claim hardware validation without a recorded physical test. Never probe unfamiliar radios with arbitrary CAT commands or activate PTT/CW/RTS/DTR during USB discovery.

Before submitting a pull request, run the applicable checks:

```sh
python3 -m unittest discover -s tests -p 'test_*.py' -v
python3 scripts/validate_site.py
cd firmware && idf.py build
```

Use the repository license for contributions. Do not include credentials, user data, or firmware binaries unless the change specifically requires a reviewed artifact.
