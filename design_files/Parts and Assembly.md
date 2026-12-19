# Parts and Assembly

## Electronics

### Electronic Parts

- ESP32-C3
- LED Matrix 4x4
- USB-C Cable.
- Single or Multicore Wires of 3 Different Colours
- Heatshrink for wires.

### Connections

| ESP32-C3 | LED Matrix |
|----------|------------|
| NC       | GND        |
| 5V       | VCC        |
| GPIO 0   | IN         |
| GND      | GND        |

## Box

### Box Parts

- 3mm Birch B/B European Laser Ply 3ply (3mm thickness)
- Translusent Cream Colour Acrylic

### Assembly

#### Box Assembly

1. Laser cut the lase ply wood and the arcyllic based on the design files.
2. Apply wood glue on the edges of the fingers on all of the laser cut pieces apart from the fornt piece.
3. Apply wood glue on the inside of the front piece and apply the laser cut acrylic piece evenly leaving equal space of the fingers on all sides.
4. Mop up excess glue with a tissue for example.
5. Let the glue cure.
6. Drill a hole of 13mm diameter on the back laser cut piece, towards the bottom.

<!-- markdownlint-disable MD033 -->
<p align="center">
    <img src="./Finished%20Character%20Light%20Box%20Images/B-Character-Light-Box-Front.jpeg" alt="Front on" height="300">
    <img src="./Finished%20Character%20Light%20Box%20Images/B-Character-Light-Box-Front-On.jpeg" alt="Front on" height="300">
    <img src="./Finished%20Character%20Light%20Box%20Images/B-Character-Light-Box-Back.jpeg" alt="Front off" height="300">
</p>

#### Electronics Assembly

1. Cut 3 wires of appropriate colours (single or multicore) about 80mm.
2. Strip about 10mm of insulation on both ends of the cut wires.
3. Solder on the ends to the ESP32-C3 header pins (see connections table).
4. Apply about 10mm heat shrink around the exposed wire and the pin.
5. Solder on the wires to the LED matrix (see connections table).
6. Use black tape to secure the LED matrix in the centre of the acrylic piece.
7. Apply bluetac or opaque tape over the red led on the ESP32-C3.
8. Thread a USB-C cable through from the hole at the back of the Character Light Box.
9. Connect the ESP32-C3 to it
10. Close the front laser ply cutout piece.
11. Connect the cable to a power source, like a computer.
