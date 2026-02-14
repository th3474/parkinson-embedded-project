# Parkinson Monitor

Small PlatformIO/Arduino project that reads an ADXL345 accelerometer, computes an FFT on a sliding window of acceleration magnitude, and displays tremor/dyskinesia indicators on an ILI9341 TFT display.

This repository contains firmware for an ATmega32U4-based Feather (`feather32u4`) that:
- samples acceleration magnitude at ~52 Hz using Timer1
- collects a 128-sample window (~2.46 s)
- runs an FFT (arduinoFFT) and computes power in frequency bands for tremor (3–5 Hz) and dyskinesia (5–7 Hz)
- displays two vertical bars on an ILI9341 TFT to indicate intensity and prints a peak frequency and a short textual assessment

## Quick facts

- Board / environment: `feather32u4` (see `platformio.ini`)
- MCU: ATmega32U4
- Sample rate: ~52 Hz (Timer1)
- Window size: 128 samples

## Hardware

Required parts:
- Adafruit/compatible ATmega32U4 Feather (or another board compatible with `feather32u4` PlatformIO env)
- ADXL345 accelerometer (I2C)
- ILI9341 SPI TFT display (using Adafruit ILI9341 library)
- Wiring wires and a 3.3V power source (board provides 3.3V)

Suggested wiring (match your hardware; pins below reflect the pin definitions used in `src/main.cpp`):

- ILI9341 TFT:
  - DC  -> Arduino pin 9  (configured as `TFT_DC`)
  - CS  -> Arduino pin 10 (configured as `TFT_CS`)
  - MOSI, MISO, SCLK -> hardware SPI pins (use your board's SPI / ICSP header)
  - VCC -> 3.3V
  - GND -> GND

- ADXL345 accelerometer (I2C):
  - SDA -> SDA (board I2C SDA)
  - SCL -> SCL (board I2C SCL)
  - VCC -> 3.3V (do NOT power ADXL345 with 5V unless your module has a regulator/level shifting)
  - GND -> GND

Notes:
- `src/main.cpp` calls `Wire.begin()` and uses the Adafruit ADXL345 library, so the ADXL345 must be connected to the board's I2C pins.
- The TFT uses SPI — check your feather's hardware SPI pins (or the ICSP header) and wire MOSI/MISO/SCK accordingly.

## Software / Dependencies

Dependencies are declared in `platformio.ini` and will be installed automatically by PlatformIO when you build:

- Adafruit GFX Library
- Adafruit ADXL345
- Adafruit ILI9341
- arduinoFFT

PlatformIO will use the `feather32u4` env defined in `platformio.ini`.

## Build & Upload (macOS, zsh)

From the project root you can build and upload using PlatformIO CLI (or use the PlatformIO IDE extension):

```bash
# build
pio run

# upload to the `feather32u4` environment
pio run -t upload -e feather32u4

# open serial monitor at 9600 baud
pio device monitor -b 9600
```

If you use the PlatformIO extension in VS Code, choose the `feather32u4` environment and use the UI buttons to build/upload/monitor.

## How it works (short technical overview)

Inputs:
- 3-axis acceleration from ADXL345

Processing pipeline (in `src/main.cpp`):
1. Timer1 ISR triggers sample collection at ~52 Hz.
2. Magnitude of acceleration vector is computed and stored in a circular buffer (size 128).
3. When the buffer fills, the code computes the mean, subtracts it (DC removal), and runs an FFT (arduinoFFT).
4. It computes power in frequency bands:
   - Tremor band: 3.0–5.0 Hz
   - Dyskinesia band: 5.0–7.0 Hz
5. Based on peak frequency & band power, it updates two vertical bar indicators on the TFT and prints a short textual assessment (Low/High Tremor, Low/High Dyskinesia, No Symptoms).

Outputs:
- ILI9341 TFT showing tremor and dyskinesia intensity bars, peak frequency, and assessment
- Serial log lines with peak frequency and computed intensity values

Success criteria
- The ADXL345 initializes successfully (the code will halt on failure and print a message to Serial)
- Real-time-ish updates on the TFT every time a buffer window is processed (~2.5 s)

Edge cases & notes
- If `ADXL345 not detected` is printed and the device appears not to boot, double-check I2C wiring, VCC (3.3V), and that the ADXL345 module uses 3.3V logic.
- The sampling timer is tuned to ~52 Hz in `sensorSetup()` using Timer1 constants — changing the sample rate requires adjusting FFT settings and `BUFFER_SIZE` if needed.
- The FFT magnitude threshold (peakMag > 0.3) and scaling are empirical — you may want to tune them for your sensor/placement.

## Project structure

- `platformio.ini` — PlatformIO env and library dependencies
- `src/main.cpp` — firmware (sampling, FFT, display updates)
- `include/` — header files (if any)
- `lib/` — local libraries (if any)
- `test/` — tests (placeholder)

## Troubleshooting

- ADXL345 initialization fails:
  - Check SDA/SCL wiring and power (3.3V), ensure GND common between modules
  - Try scanning I2C bus from another sketch or board to verify address

- TFT not showing anything:
  - Verify SPI MOSI/MISO/SCK wiring and CS/DC pin wiring
  - Confirm TFT power and that the ILI9341 library is initialized (no crash on tft.begin())


## License

N/A