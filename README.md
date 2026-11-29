# E-ink Lanyard
This is the firmware for a lanyard card holder using a 1.54" Waveshare/Dalian Good Display e-paper display, and an ESP32C3.  
  
Wiring:
| ESP32C3 | E-paper display |
| :--- | :--- |
| GPIO2 | CS |
| GPIO3 | DC |
| GPIO4 | RST |
| GPIO5 | BUSY |
| GPIO8 | CLK |
| GPIO11 | DIN |
| 5V | VCC |
| GND | GND |

A push-to-make button can be added between `GPIO6` and `GND` to reload the current message, and between `GPIO21` and `GND` to cycle to the next message, or back to the start once the end has been reached.
