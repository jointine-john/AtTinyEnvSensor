# Digispark test node

A quick way to test the 433 MHz link without building a stripboard node. A
Digispark is an ATtiny85 with a USB bootloader (Micronucleus), so it flashes
over USB with no programmer.

It uses the sensor node's own radio, I²C and sensor drivers (the files in
`src/` other than `main.c` just include them from `../sensor-node/src`). The
frames it sends are identical to a real node's, so the receiver needs no
changes. It shows up as **node 251** and transmits every **10 seconds**.

## Wiring

| Digispark | Connects to |
|---|---|
| P1 | STX882 DATA |
| 5V | STX882 VCC |
| GND | STX882 GND |
| P0 | sensor SDA (optional) |
| P2 | sensor SCL (optional) |

Add the 17.3 cm antenna wire to the STX882. The onboard LED shares P1, so it
flickers while a frame goes out.

Power comes from USB (5 V) or the 5V pin. The STX882 is fine at 5 V. A bare
SHT40 is a 3.3 V part, so check that your sensor breakout has a regulator
(GY-21 boards usually do).

## Environments

| Environment | Sends |
|---|---|
| `radio` (default) | Fake temperature stepping 20.00 → 21.90 °C, 50 % RH. Only the transmitter needs wiring |
| `sht40` | Real readings from an SHT40 |
| `htu21d` | Real readings from an HTU21D / SHT21 / Si7021 (GY-21) |

## Flashing

One-off setup, so Micronucleus can reach the board without root:

```sh
echo 'SUBSYSTEMS=="usb", ATTRS{idVendor}=="16d0", ATTRS{idProduct}=="0753", MODE="0666"' \
  | sudo tee /etc/udev/rules.d/49-micronucleus.rules
sudo udevadm control --reload-rules
```

Then **unplug the Digispark**, start the upload, and plug it in when asked:

```sh
cd digispark
pio run -t upload            # or: pio run -e sht40 -t upload
```

The bootloader only listens for about 5 seconds after power-up, then starts
the program. To reflash, unplug it and plug it back in while the upload is
waiting.

Do **not** run `pio run -t fuses` here. The Digispark's fuses select its
16.5 MHz PLL clock and keep the bootloader. If they are overwritten, the only
fix is an ISP programmer.

## Differences from the real node

- Runs at 16.5 MHz instead of 1 MHz. Bit timing comes from `F_CPU`, so the
  frames are the same.
- Leaves P3/P4 (the USB lines) as inputs. P3 has a 1.5 kΩ pull-up, so
  driving it low as the sensor node does would waste about 3 mA.
- Ignore its battery reading and current draw. It reports VCC (about 5 V on
  USB), and its power LED and regulator use far more than the stripboard
  node.

On the receiver, `node 251:` lines appear in the serial monitor and "ATtiny
sensor 251" appears in Home Assistant. Delete that device when you're done.
