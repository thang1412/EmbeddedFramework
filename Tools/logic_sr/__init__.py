"""Logic Analyzer .sr parser package.

Public API
----------
    from logic_sr import main
    sys.exit(main())   # CLI entry point

Submodules
----------
    cli          - Command-line argument parsing and dispatch
    reader       - .sr zip metadata and segment reading
    transitions  - Probe transition extraction from RLE segments
    protocols    - Protocol decoders (uart, spi, i2c, can, generic)

Example
-------
    python -m logic_sr <path-to-.sr> --protocol uart --probe 0 --output text
"""

from .cli import main

__all__ = ["main"]
