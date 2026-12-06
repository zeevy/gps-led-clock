# GPS clock 32x8 case

A 3D printed case for the [GPS clock with a 32x8 LED matrix](https://github.com/zeevy/gps-led-clock). Version 2 prints the front in two colours with the AMS. The board, the GPS board and the antenna all mount on the back panel. The USB cable plugs straight into the board. The case comes upright or tilted back 12 degrees. There are two back panels for an Arduino Nano with no header pins. One holds it with a snap clip, the other with pins you melt over.

| Front | Back |
|:---:|:---:|
| <img src="images/v2_front.png" alt="Case v2 from the front, a thin black band round the grey LED window" width="420"> | <img src="images/v2_back.png" alt="Case v2 from the back, vents, the U cut for the USB cable, the cable tie grooves and the antenna window" width="420"> |

## Files

| File | What it is |
|---|---|
| `gps_clock_case_v2.3mf` | Bambu Studio project. Plate 1 is the upright case and plate 2 the tilted case, both in two colours. Plates 3 and 4 are the back panels for a headerless Nano, with a snap clip or with melt pins. Print one case and one panel. |
| `gps_clock_case_v2.scad` | OpenSCAD source for v2. All sizes are parameters at the top of the file. |
| `stl/` | v2 parts as STL: `case_body` (upright), `case_body_tilt`, `case_bezel`, `case_window`, `back_panel_nano_clip` and `back_panel_nano_stake`. |
| `images/` | Pictures used in this README. |

## Size

The case is 150 x 46 x 36 mm. The vertical edges have a 4 mm radius, and the front edge is rounded with a 3 mm radius. The upright case stands 47.5 mm tall on its feet.

- The front stays 150 x 46 mm. That leaves an 11 mm border at the ends and 7 mm at the top and bottom around the 128 x 32 mm LED area. A 2.1 mm black band goes round the LEDs, with 1.5 mm of grey between the LEDs and the band. The rest is grey.
- The depth goes from 31 mm to 36 mm. This gives at least 6 mm of wire space between the LED module and the parts on the boards on the back panel.
- 36 mm deep fits boards with wires soldered straight to the pads. Header pins need about 40 mm, and push-on jumper wires need about 55 mm. Change `case_d` in the `.scad` file for those.

## Upright or tilted

| Upright | Tilted back 12 degrees |
|:---:|:---:|
| <img src="images/v2_side_upright.png" alt="Side view of the upright case on a table" width="260"> | <img src="images/v2_side_tilt.png" alt="Side view of the tilted case on a table, leaning back on wedge feet" width="260"> |

The tilted case has wedge feet, 6.2 mm high at the front and 1.5 mm at the back. It is easier to read on a desk. Both cases use the same back panels.

## Back panels

Both panels are for an Arduino Nano with no header pins (43.2 x 18.5 mm, mini USB). They have the same U cut for the USB cable, the same cable tie next to it and the same GPS mount. Only the way the Nano is held is different.

The Nano drops into a snug frame and sits on four posts under its corner holes. It sits 4.5 mm off the panel, so the CH340 chip and the crystal under the board have room. No cable ties are needed for the board. The frame walls stop at the top face of the board, so every pad stays open for soldering. There is no wall in front of the USB socket, so the plug has room.

| Snap clip, plate 3 | Melt pins, plate 4 |
|:---:|:---:|
| <img src="images/v2_frame_clip.png" alt="Empty Nano frame with two lips at the USB end, two pins and a wide snap clip at the far end" width="420"> | <img src="images/v2_frame_stake.png" alt="Empty Nano frame with four tall pins at the corners" width="420"> |

Snap clip: two pins at the far end, two lips at the USB end and one 9 mm wide clip at the far end. The clip starts in a pocket 1.2 mm from the outside face, so it is 9 mm long. It gets thinner from 1.8 mm at the root to 1.3 mm at the hook, so it bends gently and does not snap. The hook reaches only 0.7 mm over the board.

1. Slide the USB end of the Nano under the two lips.
2. Press the far end down until the clip clicks.

To take the Nano out, push the clip back with a fingernail and lift the far end.

Melt pins: four 1.5 mm pins go up through the corner holes and stick out 2 mm past the board. Press the Nano down on the pins. Then press each tip with a soldering iron until it spreads into a small dome over the hole. Use an old tip, because PETG sticks to it. This holds the board for good. To take it out, cut the domes off.

The GPS board is held the same way on both panels. It sits on four posts right on top of the antenna. A 2.5 mm pin on each post goes up through the board hole and sticks out 2 mm. Melt the tips the same way as the Nano pins, so the GPS board needs no screws.

<img src="images/v2_gps_pins.png" alt="Antenna pocket with four GPS posts round it, each with a pin on top" width="420">

The `.scad` file can also make panels with low ribs and cable ties for a Nano, an ESP32-C3 Super Mini or a Wemos D1 Mini. Set `board` to `nano`, `esp32c3_mini` or `d1_mini`.

## What changed from v1

- The separate display ring is gone. A 2.1 mm black band round the LED window prints as part of the case. The rest of the front and the window print in grey.
- The LED pocket is 129 x 33.6 mm. v1 was 129 x 33 mm, which gave no gap for the 33 mm wide module.
- Four snap hooks hold the LED module against the window. In v1 nothing held it in place. Each arm is 6.5 mm wide. It gets thinner from 2.0 mm at the root to 1.5 mm at the hook, so the bend is spread along the arm. A solid rib, 4 mm high and 1 mm deep, sits behind the root of each arm and makes the root stronger.
- The back panel uses four M3 countersunk self-tapping screws in corner posts, with 2.5 mm pilot holes. v1 had two screws, one at each end. The 90 degree countersinks let the heads sit flush. The panel prints face down, so each countersink is a 45 degree overhang and needs no supports.
- The back panel sits in its recess with a 0.2 mm gap on each side. It is now 4 mm thick, so 2.5 mm of straight hole stays under each countersink.
- The Nano sits in a snug frame and is held by a snap clip or by melted pins, so it needs no cable ties.
- The USB cable plugs straight into the board, and the board feeds 5V to the LED module and the GPS. The cable leaves through a U cut in the bottom edge of the back panel. The U cut is open at the edge, so the cable goes in with the plug already in the board. A cable tie holds the cable to the panel, so a pull on the cable does not reach the USB socket. v1 had two 4.5 mm holes.
- The antenna sits in a pocket in the back panel, facing out. A 23 x 23 mm window, 2 mm smaller than the antenna, lets the antenna face show, and a 1.2 mm lip holds its edge. The GPS board goes on four posts right on top of the antenna and holds it down. A pin on each post goes through a board hole and you melt its tip, so the GPS board needs no screws. This frees about 40 mm of the panel, which gives room for the USB plug.
- Vents are only on the bottom wall and the back panel, so the top stays clean. The LEDs make very little heat.
- The front edge is rounded. Its first 0.9 mm is a 45 degree chamfer, so it prints on the plate without supports.
- No supports are needed. Supports are off in the 3MF.

## Parts and colours

<img src="images/v2_plate.png" alt="Plate 1, the upright case with its front face down" width="300">

Plate 2 is the same with the wedge feet. The back panels print outside face down, one per plate. Their pictures are in the back panels section above.

| Part | Filament |
|---|---|
| `case_body` or `case_body_tilt` | 1, PETG grey (`#898989`) |
| `case_bezel`, the 2.1 mm band round the window | 2, PETG black (`#161616`) |
| `case_window`, the 0.68 mm skin over the LEDs | 1, PETG grey |
| `back_panel_nano_clip` or `back_panel_nano_stake`, plates 3 and 4 | 1, PETG grey |

The three case parts are one object in Bambu Studio, and each part has its own filament. The colour changes happen only in the first 10 layers, about 6 changes in all. After that the case prints in grey only.

> [!TIP]
> If you want the LEDs hidden until they light up, set `case_window` to black. Print a test first. Black PETG at 0.68 mm lets much less light through.

## Print settings

| Setting | Value |
|---|---|
| Printer | Bambu Lab P1S with AMS, 0.4 mm nozzle |
| Process | 0.16mm Optimal @BBL X1C (0.2 mm first layer) |
| Filament | Generic PETG, nozzle 255 °C, bed 70 °C |
| Plate | Textured PEI |
| Walls | 5 |
| Infill | 30% grid |
| Top and bottom shells | 6 top layers, 4 bottom layers |
| Supports | Off |
| Prime tower | On, 35 mm wide (only the case plates use it) |

Bambu Studio 2.9 gives these estimates. The case figures include both colours.

| Plate | Time | Filament |
|---|---|---|
| 1, case upright | about 2 h | about 56 g grey and 3 g black |
| 2, case tilted | about 2 h | about 57 g grey and 3 g black |
| 3, back panel, snap clip | about 55 min | about 21 g |
| 4, back panel, melt pins | about 53 min | about 21 g |

## What you need

- Arduino Nano with no header pins, already flashed
- NEO-6M GPS board (GY-NEO6MV2) with its 25 x 25 mm patch antenna, set to 9600 baud (see the main README)
- 32x8 LED module made of 4 MAX7219 modules, 128 x 33 x 15 mm, with no header pins
- 4 M3 x 12 countersunk (flat head) self-tapping screws for the back panel, with a head 6 mm across or less
- Soldering iron with an old tip, to melt the pins that hold the Nano and the GPS board
- 1 cable tie, 2.5 to 3.6 mm wide, for the USB cable
- Mini USB cable, up to 5.5 mm thick. The hard part of the plug should be 22 mm long or less.
- 5V USB charger, 1 A or more

## Assembly

1. Flash the clock firmware onto the board before you start.
2. Push the LED module face down into the case until the four hooks click over the ends of the PCB. The hooks are stiff, so press one end at a time, on the PCB near the hooks.
3. Put the antenna in its pocket, ceramic side down, flat on the lip. The ceramic face shows through the window. Turn the antenna so its cable comes out at the gap in the pocket wall.
4. Put the GPS board on the four pins, on top of the antenna, with its components facing away from the panel. Hold it down so it presses the antenna, and melt each pin tip with the soldering iron. If the antenna is loose, put a thin piece of foam tape on its back first.
5. Fit the Nano in the frame, with its components facing away from the panel and its USB socket towards the U cut. The back panels section shows how for the clip and for the pins.
6. Plug the USB cable into the Nano. Lay the cable along the panel and through the U cut. Hold it to the panel with the cable tie, through the two small slots next to the U cut.
7. Solder the wires on the top side of the Nano.
8. Put the back panel on with the U cut at the bottom, on the side with the feet. Check that the cable sits in the U cut. Fit the four countersunk screws. Stop when the screws are snug, because PETG posts strip if you force them.

The antenna looks out of the back of the clock. Keep the back towards a window so the GPS gets a fix.

## Wiring

This matches the [wiring in the firmware README](../README.md#wiring).

<img src="../docs/images/wiring.svg" alt="Wiring diagram: Nano D8 to GPS TX, D9 to GPS RX through a 1k and 2k divider, D11, D13 and D10 to the LED DIN, CLK and CS, and 5V and GND to both boards" width="720">

| From | To |
|---|---|
| GPS TX | Nano D8 |
| GPS RX | Nano D9, through a 1k/2k divider. Optional, only needed to send settings to the GPS |
| GPS VCC, GND | Nano 5V, GND |
| LED DIN | Nano D11 (MOSI) |
| LED CLK | Nano D13 (SCK) |
| LED CS | Nano D10 (SS) |
| LED VCC, GND | Nano 5V, GND |

Power comes from the USB cable through the Nano. The LED module and the GPS take 5V from the Nano 5V pin. On many Nano boards a 0.5 A diode sits between the USB socket and 5V. The clock at the firmware brightness of 10 out of 15 should stay well under that. Do not run all the LEDs at full brightness.

The GPS uses D8 and D9, not RX0 and TX1. So you can update the firmware through the same USB cable with the back panel closed and everything connected.

## Change the design

Open `gps_clock_case_v2.scad` in OpenSCAD. These are the parameters you are most likely to change.

| Parameter | Default | What it does |
|---|---|---|
| `case_d` | 36 | Case depth in mm |
| `tilt` | 0 | Leans the clock back by this many degrees. The tilted case uses 12. |
| `corner_r`, `front_r` | 4, 3 | Radius of the vertical edges and of the front edge |
| `wall_mount` | false | Set to true for two keyhole slots on the back, 70 mm apart, with the spacing engraved. Only for the panels with cable ties. |
| `bezel_w` | 2.1 | Width of the black band round the LED window |
| `window_gap` | 1.5 | Grey space between the LED area and the black band |
| `led_h` | 15 | LED module height, LED face to back of the PCB. Sets where the hooks catch. |
| `finger_t`, `finger_t1`, `finger_w` | 2.0, 1.5, 6.5 | LED hook arm thickness at the root and at the hook, and its width |
| `finger_rib_h`, `finger_rib_b` | 4, 1 | Height and depth of the rib behind each hook root. Bigger makes the hooks stiffer and harder to snap in. |
| `lock_tabs_on` | `false` | Adds four tall tabs on the back panel that sit behind the LED hooks so they cannot bend back. Off, because they make the panel 26 mm tall instead of 12.8 mm. |
| `board` | `"nano_clip"` | Back panel to build: `nano_clip` or `nano_stake`. The file also has `nano`, `esp32c3_mini` and `d1_mini`, with ribs and cable ties. Board sizes are in the `boards` table. |
| `plug_l` | 22 | Hard part of the USB plug. A fit check stops the build if there is no room for the plug and the cable bend. |
| `ant_h` | 8 | Antenna thickness with its foam pad, measured on the real antenna. Sets the height of the GPS posts. |
| `ant_hole` | 23 | Size of the antenna window. 2 mm smaller than the 25 mm antenna, so a 1 mm lip holds it. |
| `nh_dx`, `nh_dy`, `nh_d` | 40.64, 15.24, 1.8 | Headerless Nano corner hole spacing and hole size |
| `gps_hole_dx`, `gps_hole_dy` | 31, 20.6 | GPS board hole spacing |
| `gps_hole_d`, `gps_pin_d` | 3, 2.5 | GPS board hole size and the pin that goes through it |
| `cable_d` | 4.5 | USB cable thickness. The U cut is 1 mm wider. |
| `screw_pilot_d` | 2.5 | Pilot hole for the M3 self-tapping screws |
| `csk_d` | 6.4 | Countersink size for the back panel screws. It is 90 degrees, so it prints without supports. |
| `panel_gap` | 0.2 | Gap per side between the back panel and its recess |

Export each part to STL with these commands.

```bash
openscad -D 'part="case_body"'   -o stl/case_body.stl   gps_clock_case_v2.scad
openscad -D 'part="case_body"' -D 'tilt=12' -o stl/case_body_tilt.stl gps_clock_case_v2.scad
openscad -D 'part="case_bezel"'  -o stl/case_bezel.stl  gps_clock_case_v2.scad
openscad -D 'part="case_window"' -o stl/case_window.stl gps_clock_case_v2.scad
openscad -D 'part="back_panel"' -D 'board="nano_clip"'    -o stl/back_panel_nano_clip.stl    gps_clock_case_v2.scad
openscad -D 'part="back_panel"' -D 'board="nano_stake"'   -o stl/back_panel_nano_stake.stl   gps_clock_case_v2.scad
```

To see a back panel with the boards, the plug and the cable in place, open the file with `part = "panel_view"` and pick the `board`. The file also has fit checks. OpenSCAD stops with a message if a change makes two parts collide.

> [!WARNING]
> Some sizes come from datasheets or from the v1 source, not from a real board. Check these before you print: the LED module height (15 mm), the GPS board hole spacing (31 x 20.6 mm) and hole size (3 mm), the USB plug length, and the board sizes in the `boards` table. For the headerless Nano panels, also check the corner hole spacing (40.64 x 15.24 mm), the hole size (1.8 mm), and that no part under the board is taller than 4.5 mm. If the hooks do not click, measure your module and change `led_h`.

## Old v1 case

v1 was a case of 150 x 47.4 x 31 mm, a back panel of 146.25 x 42.25 x 5.9 mm and a separate 1.4 mm display ring. v2 fixes the problems found in it, which are listed above. The v1 STL files and the first OpenSCAD source were in the `assets` folder of this repo. They are still in the git history.

## Firmware

The clock code is in this repo, see the [main README](../README.md). It is a PlatformIO project for the Arduino Nano.

## License

MIT, same as the firmware repo.
