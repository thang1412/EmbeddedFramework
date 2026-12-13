# Tools

Host-side utilities for EmbeddedFramework. Python tools use the repository-level
`pyproject.toml` and `uv.lock`; they do not run on target hardware.

## Documentation check

`check_docs.py` validates:

- every relative Markdown link resolves;
- official files (`README.md`, `AGENTS.md`, `Documents/`, `rules/`,
  `standards/`) do not link to a specific path under `plans/`;
- official files do not hardcode a dated plan directory name.

The `plans/` directory itself may be linked; a specific task plan may not.

Run with the system interpreter:

```sh
python Tools/check_docs.py
```

Or with the uv-managed environment:

```sh
uv run python Tools/check_docs.py
```

Exit code is non-zero when a broken link or plan-policy violation is found.
