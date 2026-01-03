# ESP32-S3 + ST7735: two-page menu demo

[Türkçe](README.tr.md)

A small ESP-IDF example that drives a 128x128 ST7735 SPI display from an ESP32-S3. A push button switches between two text pages and a toggle switch selects dark or light mode.

It uses no external display library: SPI setup, panel initialization, a 5x7 ASCII font and text drawing all live in [`main/main.c`](main/main.c). Everything runs in a single FreeRTOS task (`app_main`) that polls the inputs, so it is a starting point to read and modify, not a full menu framework.

## How it works

At startup `app_main()`:

1. Sets the DC and RST pins as outputs.
2. Starts the SPI bus (SPI2, 20 MHz, mode 0) and adds the display as a device.
3. Resets and initializes the panel.
4. Configures the button and switch as inputs with pull-ups.

It then loops about every 20 ms. When the switch position changes, the colors are updated and the current page is redrawn. When a button press is detected (with a 50 ms debounce), it moves to the next page. The screen is only redrawn on these events, including once at startup.

| Function | What it does |
|---|---|
| `lcd_cmd()`, `lcd_data()` | Send a command or data bytes over SPI |
| `lcd_spi_pre_transfer_callback()` | Sets the DC pin before each transfer: low for commands, high for data |
| `lcd_init()` | Hardware and software reset, sleep out, 16-bit color, orientation, display on |
| `lcd_set_window()` | Selects the rectangle to be written, applying the panel offsets |
| `lcd_fill_screen()` | Fills the screen with one RGB565 color |
| `draw_char()` | Turns one 5x7 font glyph into pixels and sends it |
| `draw_text()` | Draws a string with line breaks and wrapping |
| `draw_page()` | Clears the screen and draws the selected page |

The demo pages show short Turkish text written with ASCII letters.

## Hardware

- ESP32-S3 development board
- ST7735 SPI TFT module, 128x128
- Momentary push button
- On/off toggle switch
- Jumper wires

## Wiring

| Part | Module pin | ESP32-S3 |
|---|---|---|
| Display | SCK / SCL | GPIO12 |
| Display | MOSI / SDA | GPIO11 |
| Display | CS | GPIO10 |
| Display | DC / A0 | GPIO8 |
| Display | RST / RES | GPIO9 |
| Display | VCC, LED / BL | Check your module's datasheet (usually 3V3) |
| Display | GND | GND |
| Button | one side | GPIO1 |
| Button | other side | GND |
| Switch | common | GPIO2 |
| Switch | one throw | GND |

The button and switch use the internal pull-ups, so no external resistors are needed. Switch closed (GPIO2 low) selects dark mode; open selects light mode.

Pins are defined at the top of `main/main.c`.

## Build and flash

Requires [ESP-IDF v5.5.2](https://docs.espressif.com/projects/esp-idf/en/v5.5.2/esp32s3/get-started/index.html).

```sh
git clone https://github.com/mgurlek/esp32-st7735-freertos-menu.git
cd esp32-st7735-freertos-menu
idf.py set-target esp32s3
idf.py build
idf.py -p PORT flash monitor
```

Replace `PORT` with your serial port, for example `COM5`, `/dev/ttyUSB0` or `/dev/cu.usbmodem101`. Exit the monitor with `Ctrl+]`.

### Dev container

The repository includes a dev container based on the `espressif/idf` image. In VS Code with Docker and the Dev Containers extension, choose **Reopen in Container**, then run the build commands above. USB access from inside a container depends on your host; if the board is not visible, flash from the host.

## Adding a page

1. In `main/main.c`, add a branch to `draw_page()`:

   ```c
   } else if (page == 2) {
       draw_text(spi, 2, 10, "Page 2:\nHello!", text_color, bg_color);
   }
   ```

2. In `app_main()`, change the page count in `page = (page + 1) % 2;` from `2` to `3`.

A line holds about 21 characters. Longer text wraps automatically; `\n` starts a new line. Text that runs past the bottom of the screen is not scrolled.

## Troubleshooting

| Symptom | What to try |
|---|---|
| Image is shifted, or noisy lines at the edges | Adjust `OFFSET_X` and `OFFSET_Y`. Panels differ; `2,3`, `2,1` and `0,0` are common values. |
| Red and blue are swapped | In `lcd_init()`, change the `MADCTL` value from `0xC0` to `0xC8`. |
| Image is rotated or mirrored | Change the `MADCTL` (`0x36`) orientation bits. |
| Screen stays white or blank | Check wiring, power and the backlight pin. |

## Limitations

- Printable ASCII only; Turkish and other non-ASCII characters are not drawn correctly.
- The panel initialization is minimal (no gamma or frame rate tuning).
- Inputs are polled; no interrupts or queues.

## License

[MIT](LICENSE)
