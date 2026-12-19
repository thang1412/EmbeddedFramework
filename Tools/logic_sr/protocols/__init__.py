"""Protocol decoders for logic_sr.

Each submodule implements a protocol decoder with a consistent public API::

    decode_*_frames(...) -> list[frame_tuple]
    format_output_*(frames, output_format) -> str

Submodules
----------
    uart   - UART 8N1 decoder
    spi    - SPI decoder
    i2c    - I2C decoder
    can    - CAN decoder
    generic - Raw transition dumper

Usage
-----
    from logic_sr.protocols import uart
    frames = uart.decode_uart_frames(transitions, bit_time_samples)
    text   = uart.format_output_uart(frames, baud=9600, output_format="text")
"""
