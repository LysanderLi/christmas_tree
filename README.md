# Smart Christmas Tree

[中文](README_zh.md)

Smart Christmas Tree is a festive decoration example built on UniRTOS, using an EG800Z QuecDuino development board, a 1.54-inch 240 × 240 ST7789 LCD, a 240-LED WS2812 strip, an AHT20 temperature/humidity sensor, a photoresistor module, and an HC-SR501 PIR motion sensor.

The project combines sensor sampling, an event-driven architecture, and LED rendering. The LCD shows a Christmas-themed UI (title, outline tree, dynamic snowfall animation) with live temperature/humidity and light status. The strip provides six effects — rainbow flow, chase, blink, breathing, comet, and candy cane — cycled by a button interrupt; the effect also advances automatically each time the strip turns on from off. The strip lights up when the photoresistor voltage exceeds a threshold or motion is detected, and turns off otherwise; the on-screen Light state stays in sync.

This example demonstrates UniRTOS dual-SPI cooperation, ADC, GPIO interrupts, PWM, message queues, subscribe/publish event decoupling, and multitasking, and serves as a reference for smart decorative lighting, sensor linkage, and event-driven applications.

![](./media/christmas_tree.jpg)

## Development Resources

| Resource | Quantity | Description | How to Obtain |
| :------- | :------- | :---------- | :------------ |
| QuecDuino development board | 1 | EG800Z board; the project build configuration uses EG800ZCN_LA. | [Buy here](https://www.quecmall.com/goods-detail/2c90800b9e4a2da8019e71fa2b3000df) |
| USB data cable | 1 | Connects the PC and development board; use a data-capable USB-A to USB-C cable. | Self-provided |
| PC | 1 | Windows 10/Windows 11. | Self-provided |
| ST7789 LCD module | 1 | 1.54-inch 240 × 240, SPI interface, with CS/DC/RES/BLK pins. | Self-provided |
| WS2812 LED strip | 1 | 240 LEDs, wound on a spiral tower frame in this example; use a supply suitable for the strip load. | Self-provided |
| AHT20 module | 1 | I2C temperature/humidity sensor; this example uses software bit-bang I2C. | Self-provided |
| Photoresistor module | 1 | Analog voltage output to ADC0; voltage rises in bright environments. | Self-provided |
| HC-SR501 module | 1 | PIR motion sensor; OUT high indicates a person detected. | Self-provided |
| Momentary button | 1 | Active-low effect button, connected between PIN 50 and GND. | Self-provided |
| Jumper wires and power supply | As needed | Connect the peripherals and provide a supply suitable for the strip load. | Self-provided |

## Quick Start

### Hardware Connection

Disconnect power before wiring. Pin numbers refer to the development board pins, not GPIO numbers.

| Peripheral Signal | Board Connection | Description |
| :---------------- | :--------------- | :---------- |
| LCD VCC / GND | 3.3 V / GND | Share ground with the board. |
| LCD SDA (MOSI) | PIN 63 | SPI1_MOSI, alternate function 1. |
| LCD SCL (SCLK) | PIN 49 | SPI1_SCLK, alternate function 1. |
| LCD CS | PIN 64 | SPI1_SSn0, alternate function 1, hardware chip select. |
| LCD DC | PIN 25 | GPIO26, alternate function 0. |
| LCD RES | PIN 66 | GPIO8, alternate function 0. |
| LCD BLK | PIN 62 | PWM0, alternate function 5, backlight dimming. |
| Strip VCC / GND | Supply matching the strip specification / GND | Do not power 240 LEDs from the board's 3.3 V output; use a separate supply with common ground. |
| Strip DIN | PIN 67 | SPI0_MOSI, alternate function 1. |
| AHT20 VCC / GND | 3.3 V / GND | Share ground with the board. |
| AHT20 SCL | PIN 57 | Alternate function 4 (GPIO18), software I2C. |
| AHT20 SDA | PIN 58 | Alternate function 4 (GPIO19), software I2C. |
| Photoresistor AO | ADC0 | Analog output; default scale is 1/2 division (3.2 V max). |
| HC-SR501 VCC / GND | 5 V / GND | Power per module specification; OUT is 3.3 V logic. |
| HC-SR501 OUT | PIN 22 | Alternate function 0 (GPIO1), input sampling. |
| Effect button | PIN 50 / GND | Alternate function 0 (GPIO37), internal pull-up, falling-edge interrupt. |

1. Connect the peripherals as shown above, with a common ground.
2. The LCD uses SPI1 and the strip uses SPI0. SPI0 initialization muxes PIN 66 to SPI0_SSn0, stealing the LCD reset pin; the LCD driver verifies and restores the PIN 66 GPIO mux before every transfer. Do not remove this guard.
3. The HC-SR501 has an approximately one-minute warm-up period after power-on, during which the output may toggle repeatedly. This is normal.
4. The effect button triggers on press-to-ground; hardware debounce and a 300 ms software debounce are enabled.
5. Connect the development board to the PC with the USB data cable.

### Software Deployment

#### Setting Up the Development Environment

Refer to [UniRTOS Quick Start](https://docs.quectel.com/zh/UniRTOS/UniRTOS文档/快速上手/快速上手.html) to install the development environment, and make sure unirtos-cli is available in PowerShell.

#### Pulling the Code

Open a new PowerShell window and run:

```PowerShell
unirtos-cli new -r unirtos-maker-examples
cd unirtos-maker-examples/christmas_tree
```

#### Project Structure

```text
christmas_tree/
├── main/
│   ├── inc/
│   │   └── config.h          # Pins, peripheral parameters, effect speeds, log switches
│   └── src/
│       ├── main.c            # Application entry: boot task starts all modules
│       ├── event_manager/    # Subscribe/publish events (module decoupling)
│       ├── app_logic/        # Light/PIR event linkage driving the strip
│       ├── lcd/              # ST7789 driver, Christmas UI, snowfall, Light state
│       ├── font/             # Proportional bitmap fonts (24px body / 32px title)
│       ├── ws2812/           # Strip driver, six effects, button ISR cycling
│       ├── aht20/            # Bit-bang I2C sensor driver and sampling task
│       ├── light_sensor/     # ADC0 photoresistor sampling task
│       └── pir_sensor/       # HC-SR501 level sampling task
├── menuconfig/               # Project feature configuration
├── CMakeLists.txt            # Project build script
├── env_config.json           # UniRTOS environment configuration
├── README.md                 # English instructions
└── README_zh.md              # Chinese instructions
```

#### Modifying Configuration Parameters

All hardware and application parameters are centralized in [main/inc/config.h](main/inc/config.h).

| Category | Configuration | Description |
| :------- | :------------ | :---------- |
| Wiring | `LCD_*_PIN`, `AHT20_BB_*`, `PIR_OUT_PIN`, `WS2812_DATA_PIN`, `WS2812_KEY_PIN` and matching `*_FUNC` | Match the actual peripheral connections and pin functions. |
| Panel geometry | `LCD_WIDTH/HEIGHT`, `LCD_MADCTL`, `LCD_X/Y_OFFSET` | Adjust when changing panels or fixing image shift/mirroring. |
| Strip size | `WS2812_LED_COUNT` | Number of LEDs, default 240. |
| Effect speed | `WS2812_FRAME_MS`, `WS2812_HUE_STEP_X256`, `WS2812_CHASE_STEP_MS`, `WS2812_BLINK_PERIOD_MS`, `WS2812_BREATH_PERIOD_MS`, `WS2812_COMET_*`, `WS2812_CANDY_*` | Frame rate and motion speed of each effect. |
| Brightness | `WS2812_BRIGHTNESS`, the `lcd_set_backlight()` call value | Strip and LCD backlight brightness. |
| Linkage threshold | `STRIP_LIGHT_ON_MV` | Strip lights when the photoresistor voltage exceeds this value (mV) or motion is detected; default 1700. |
| Power-on cycling | `WS2812_CYCLE_ON_POWER` | 1 = advance to the next effect on off-to-on; 0 = keep the last effect. |
| Sampling periods | `LIGHT_PERIOD_MS`, `PIR_PERIOD_MS` | Photoresistor and PIR sampling periods. |
| Log switches | `LOG_AHT20/LIGHT/LCD/PIR/WS2812_ENABLE` | Per-module periodic data logs; error logs always print. |

#### Building the Project

Run the following in PowerShell:

```PowerShell
unirtos-cli env-setup
unirtos-cli build -m EG800ZCN_LA
```

The module selection matches [env_config.json](env_config.json). After a successful build, the end of the command line shows:

```Plain
SUCCESS: Unirtos project built successfully!
```

Flash the generated firmware to the development board with the QFlash tool.

#### Verifying the Project

1. Power on the board and use EPAT to capture logs from startup. Refer to the [log debugging tutorial](https://www.quectel.com.cn/unirtos/docs?docs_page=快速上手/日志调试/日志调试.html). Filter logs by `[tree]`.
2. The screen should show the Christmas title, the tree with dynamic snowfall on the left, and Temp/Hum/Light rows on the right; temperature and humidity refresh every 3 seconds.
3. Shade or illuminate the photoresistor and watch the `[tree] light` voltage logs. When the voltage exceeds 1700 mV or you approach the HC-SR501 sensing area, the strip lights up and the screen shows `Light: on`; otherwise it turns off and shows `Light: off`.
4. Use the button to verify effect cycling; each change logs `effect -> name`.

| Operation | Expected Behavior |
| :-------- | :---------------- |
| Short press | Cycle through rainbow → chase → blink → breathing → comet → candy cane. |
| Strip off-to-on (linkage triggered) | Automatically advance to the next effect (when `WS2812_CYCLE_ON_POWER=1`). |
| Observe comet mode | A bright head with a fading tail spirals up the tower. |
| Observe breathing mode | Whole-strip brightness rises and falls over 3 seconds, changing color each cycle. |

The following log fragments are examples; actual values depend on the hardware and configuration:

```Plain
[tree] I event_manager_init: event: manager ready
[tree] I lcd_init: lcd: ready 240x240 offset=(0,0)
[tree] I ws2812_init: ws2812: ready pin=67 func=1 leds=240 ...
[tree] I pir_task_entry: pir: person detected
[tree] I app_logic_refresh: logic: strip on (bright=0 person=1)
[tree] I ws2812_set_on: ws2812: power-on cycle -> comet
```

If the screen stays blank, check the supply, common ground, and whether the PIN 66 reset mux is being restored (a `RST pin ... restore` warning indicates automatic recovery). If the strip stays dark, check the separate supply, common ground, DIN direction, and PIN 67 connection. If temperature/humidity shows `--`, check the AHT20 wiring and software I2C pin configuration.

## Community & Support

- [UniRTOS Community](https://forumschinese.quectel.com/c/66-category/66): Ask questions and share projects in the official forum (Chinese).
- [Quectel Forums](https://forums.quectel.com/): Discuss Quectel modules in English.
- [Report an Issue](https://github.com/UniRTOS/unirtos-maker-examples/issues): Report code or documentation problems with reproduction steps.
- [Contribute a Fix or Example](https://github.com/UniRTOS/unirtos-maker-examples/pulls): Submit a pull request with a summary and verification results.

## License

The WS2812 driver references the SPI encoding implementation of the fluid_matrix_lamp example in [unirtos-maker-examples](https://github.com/UniRTOS/unirtos-maker-examples); the event manager references the EventMesh design of [QuecPython solution-wearable](https://github.com/QuecPython/solution-wearable).
