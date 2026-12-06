/*
 * GPS Clock 32x8 - case v2
 *
 * Case for the GPS clock firmware at https://github.com/zeevy/gps-led-clock
 * (Arduino Nano, NEO-6M GPS, 4x MAX7219 32x8 LED module). The back panel can
 * also be made for an ESP32-C3 Super Mini or a Wemos D1 Mini, or with a snug
 * frame for a headerless Nano, see `board`.
 *
 * What changed from v1 (led_case_32x8.3mf):
 * - Two colour front printed with the AMS. A thin black band round the grey
 *   window over the LEDs is part of the case, so there is no separate ring.
 * - LED pocket sized from the module datasheet (128 x 33 x 15 mm) with print
 *   clearance, plus four snap hooks that hold the module against the window.
 *   Each hook has a rib at its root. Set lock_tabs_on = true to add a tab
 *   on the back panel that locks each hook when the panel is on.
 * - Back panel held by four M3 countersunk self-tapping screws in corner
 *   posts. The 90 degree countersinks print face down with no supports.
 * - The board sits on low ribs on the back panel, with no walls round it.
 *   Cable ties go through slots in the panel and over the board: two for the
 *   Nano and the D1 Mini, one for the ESP32-C3 Mini. A headerless Nano can
 *   instead sit in a snug frame and be held by a snap clip or by melted pins.
 * - The USB cable plugs straight into the board and the board feeds 5V to
 *   the rest. The cable leaves through a U cut in the bottom edge of the
 *   back panel, and a third tie holds it to the panel.
 * - Antenna pocket in the back panel with a window 2 mm smaller than the
 *   antenna, so the antenna face shows and a 1 mm lip holds its edge. The GPS
 *   board goes on four posts right on top of the antenna and holds it down.
 *   A pin on each post goes up through a board hole. Melt the pin tips with a
 *   soldering iron to hold the board, so it needs no screws.
 * - Rounded front edge (45 degree start, so no supports) and 4 mm corners.
 * - Vents only on the bottom wall and the back panel, so the top stays clean.
 * - Feet on the bottom wall. With tilt = 12 they become wedges and the clock
 *   leans back. A notch in the back bottom edge lets the cable go down a wall.
 * - No wall mount by default. Set wall_mount = true to add two keyhole slots
 *   in the back panel, with the spacing engraved between them.
 * - Depth 36 mm to fit boards with wires soldered straight to the pads.
 *
 * Coordinates (case): X = length, Y = height when standing (Y = 0 is the
 * bottom wall with the feet), Z = depth (Z = 0 is the front face, which
 * prints on the bed).
 *
 * Export one part at a time:
 *   openscad -D 'part="case_body"'   -o stl/case_body.stl   gps_clock_case_v2.scad
 *   openscad -D 'part="case_body"' -D 'tilt=12' -o stl/case_body_tilt.stl gps_clock_case_v2.scad
 *   openscad -D 'part="case_bezel"'  -o stl/case_bezel.stl  gps_clock_case_v2.scad
 *   openscad -D 'part="case_window"' -o stl/case_window.stl gps_clock_case_v2.scad
 *   openscad -D 'part="back_panel"' -D 'board="nano"'         -o stl/back_panel_nano.stl         gps_clock_case_v2.scad
 *   openscad -D 'part="back_panel"' -D 'board="esp32c3_mini"' -o stl/back_panel_esp32c3_mini.stl gps_clock_case_v2.scad
 *   openscad -D 'part="back_panel"' -D 'board="d1_mini"'      -o stl/back_panel_d1_mini.stl      gps_clock_case_v2.scad
 *   openscad -D 'part="back_panel"' -D 'board="nano_clip"'    -o stl/back_panel_nano_clip.stl    gps_clock_case_v2.scad
 *   openscad -D 'part="back_panel"' -D 'board="nano_stake"'   -o stl/back_panel_nano_stake.stl   gps_clock_case_v2.scad
 *
 * The three case parts share the same origin. Load them as parts of one
 * object in Bambu Studio and give each part its filament.
 *
 * Author: zeevy
 * License: MIT
 * Version: 2.5
 */

// Which part to build. Override with -D on the command line.
// assembly | closed | case | case_body | case_bezel | case_window | back_panel | section | panel_view
part = "assembly";

// Lean the clock back by this many degrees. 0 stands it upright. The feet
// become wedges. The tilted version in the 3MF uses 12.
tilt = 0;

// Which board the back panel is made for. Override with -D on the command line.
// nano | esp32c3_mini | d1_mini | nano_clip | nano_stake
board = "nano_clip";

$fn = $preview ? 32 : 72;
eps = 0.01;

// ============================================================================
// PRINT LAYERS (match the Bambu process: 0.2 mm first layer, 0.16 mm layers)
// ============================================================================

first_layer = 0.20;
layer       = 0.16;

// ============================================================================
// CASE SIZE
// ============================================================================

case_l        = 150;   // length (X)
case_w        = 46;    // height when standing (Y), without the feet
case_d        = 36;    // depth, front to back (Z)
corner_r      = 4;     // radius of the vertical edges
wall          = 3.5;   // side wall thickness
floor_t       = 5;     // front plate that holds the LED pocket
front_r       = 3;     // round on the front edge. Its first 0.9 mm is a 45 degree chamfer, so it prints without supports.

// ============================================================================
// TWO COLOUR FRONT
// ============================================================================

skin_t   = first_layer + 3 * layer;   // 0.68 mm window over the LEDs (4 layers)
bezel_t  = first_layer + 9 * layer;   // 1.64 mm black front band (10 layers)
bezel_w  = 2.1;                       // width of the black band round the window, the rest of the front is grey
bezel_r  = 1;                         // outer corner radius of the black band
window_gap = 1.5;                     // grey space between the LED area (128 x 32) and the black band
window_l = 128 + 2 * window_gap;      // grey window inside the black band
window_w = 32 + 2 * window_gap;

// ============================================================================
// LED MODULE (Handson DSP-1172 or FC-16 type, 4x MAX7219)
// ============================================================================

led_l     = 128;          // datasheet length
led_w     = 33;           // datasheet width
led_h     = 15;           // datasheet height, LED face to back of the PCB
pocket_l  = led_l + 1.0;  // pocket with print clearance
pocket_w  = led_w + 0.6;

// Snap hooks that hold the module against the window. Measure your module
// height (LED face to back of the PCB) and set led_h if it is not 15 mm.
finger_t  = 2.0;          // hook arm thickness at the root
finger_t1 = 1.5;          // hook arm thickness at the hook. The taper spreads the bend.
finger_w  = 6.5;          // hook arm width
finger_y  = 9.75;         // arm centre from mid height, keeps clear of the end pads
finger_z0 = 3.0;          // the arm starts here, inside the front plate
finger_rib_h = 4.0;       // solid rib behind the arm root, this high above the front plate
finger_rib_b = 1.0;       // and this deep behind the arm. 0 for no rib. Tall and thin
                          // gives more strength than short and deep for the same bend.
                          // A deeper rib makes the arm stiffer, so it is harder to
                          // press the module in and the arm may crack.
// Lock tabs on the back panel. Each one drops in right behind a hook arm when
// the panel goes on, so the arm cannot bend back and the hook cannot let go.
// Off by default. They make the panel 26 mm tall instead of 12.8 mm.
lock_tabs_on = false;
lock_gap  = 0.2;          // gap between the tab and the back of the arm
lock_z    = 10;           // the tab reaches down to here (Z), above the rib
lock_w    = 5;            // tab width (Y), a little less than the arm
finger_slot = 0.6;        // with no rib: gap round the arm root, cut into the front
                          // plate, so the arm is longer and bends more gently
hook      = 1.5;          // how far the hook reaches over the PCB end
hook_gap  = 0.1;          // play between hook and PCB

// ============================================================================
// BACK PANEL AND SCREWS (M3 self-tapping, pan head, 10 mm long)
// ============================================================================

panel_t       = 4;      // back panel thickness
panel_gap     = 0.2;    // gap per side between panel and its recess
recess_w      = wall / 2;
screw_pilot_d = 2.5;    // pilot hole in the posts for M3 self-tapping screws
screw_clear_d = 3.4;    // through hole in the panel
csk_d         = 6.4;    // countersink size at the outside face. A 90 degree
                        // M3 flat head up to 6 mm sits flush or just below.
                        // Face down on the bed the cone is a 45 degree
                        // overhang, so it needs no supports.
csk_h         = (csk_d - screw_clear_d) / 2;   // countersink depth for 90 degrees
boss_d        = 7;      // corner post diameter
boss_xy       = 6.5;    // corner post centre from the outer edges
pilot_depth   = 14;     // pilot depth in the corner posts

// ============================================================================
// BOARD ON THE BACK PANEL (wires soldered on the top side, USB socket at one
// short end). The board sits on low ribs with no walls round it. Cable ties
// go out through a slot in the panel, along a groove on the outside, back in
// through the other slot and over the top of the board.
//
// One row per board. Positions are in mm from the USB end of the board.
//   l, w      board size
//   pcb       board thickness
//   usb_over  how far the USB socket sticks out past the board edge
//   top_h     tallest part on the top side (USB socket or module)
//   rib_h     how far the board sits off the panel
//   slot_y    tie slot inner edge from the board centre line
//   ties      where the ties cross the board
//   ribs      where the ribs are
// ============================================================================

boards = [
  // name            l      w     pcb  usb_over top_h rib_h slot_y ties          ribs
  // Arduino Nano, mini USB. Slots fit any board up to 30 mm wide.
  ["nano",          43.2,  18.5, 1.6, 1.6,     4.0,  3.0,  15,    [9.6, 32.6],  [9.6, 32.6]],
  // ESP32-C3 Super Mini and the Robocraze ESP32-C3 Mini, USB-C. One tie in
  // the middle pulls the board down on two ribs near its ends.
  ["esp32c3_mini",  22.52, 18,   1.0, 1.0,     3.3,  3.0,  10,    [12],         [3, 19.5]],
  // Wemos D1 Mini (ESP8266), micro USB on the top side.
  ["d1_mini",       34.2,  25.6, 1.0, 0.8,     3.5,  3.0,  13.8,  [12, 29],     [12, 29]],
  // Headerless Arduino Nano in a snug frame (see NANO FRAME). No ties. It
  // sits 4.5 mm off the panel so the CH340 and the crystal under it clear.
  ["nano_clip",     43.2,  18.5, 1.6, 1.6,     4.0,  4.5,  0,     [],           []],
  ["nano_stake",    43.2,  18.5, 1.6, 1.6,     4.0,  4.5,  0,     [],           []],
];

bi = search([board], boards)[0];
assert(bi != [], "unknown board name");
brd = boards[bi];
board_l     = brd[1];
board_w     = brd[2];
board_pcb   = brd[3];
usb_over    = brd[4];
board_top_h = brd[5];
board_rib_h = brd[6];
slot_y      = brd[7];
tie_pos     = brd[8];
rib_pos     = brd[9];

// How the board is held: "ties" (ribs and cable ties), "clip" or "stake"
mount = board == "nano_clip" ? "clip" : board == "nano_stake" ? "stake" : "ties";

board_x0      = 54.4;  // USB end of the board (X), the same for every board
tie_gap_w     = 5;     // slot length, fits a 2.5 to 3.6 mm wide tie
tie_slot_w    = 2.0;   // slot width, fits the tie thickness
tie_groove_d  = 1.4;   // groove on the outside so the tie sits flush
rib_w         = 3;     // width of each rib

// ============================================================================
// NANO FRAME (boards nano_clip and nano_stake, headerless Nano only)
// The board drops into a snug frame and sits on four posts under its corner
// holes. The frame walls stop at the top face of the board, so every edge pad
// stays open for soldering. The USB end has no wall in the middle, so the
// plug has room.
//   nano_clip:  two pins at the far end, two lips at the USB end and one
//               wide snap clip at the far end. Slide the USB end under the
//               lips, then press the far end down until the clip clicks.
//   nano_stake: four pins that stick out past the board. Melt each tip with
//               a soldering iron so it spreads over the hole.
// ============================================================================

nh_dx      = 40.64;   // corner hole spacing along the board (1.6 inch)
nh_dy      = 15.24;   // corner hole spacing across the board (0.6 inch)
nh_d       = 1.8;     // corner hole size, measure yours
frame_gap  = 0.2;     // play per side between the board and the frame
frame_t    = 1.2;     // frame wall thickness
usb_gap_w  = 12.4;    // no frame here at the USB end, room for the plug
npost_d    = 3.2;     // posts under the corner holes
npin_d     = 1.5;     // pins that go up through the corner holes
stake_tip  = 2.0;     // how far a stake pin sticks out past the board, to melt over
hold_gap   = 0.15;    // play between the board top and the lips or the clip hook
lip_over   = 1.0;     // the two lips at the USB end reach this far over the board
lip_t      = 1.4;     // lip thickness
clip_w     = 9;       // clip width. Wide, so it is strong.
clip_t0    = 1.8;     // clip thickness at the root
clip_t1    = 1.3;     // clip thickness at the hook. The taper spreads the bend.
clip_gap   = 0.35;    // play between the clip and the board end
clip_hook  = 0.7;     // how far the hook reaches over the board
clip_skin  = 1.2;     // the clip starts in a pocket this far from the outside
                      // face, so it is longer and bends more gently

// ============================================================================
// USB CABLE (plugs straight into the board, the board feeds 5V to the rest)
// ============================================================================

cable_d       = 4.5;   // cable outer diameter, measure yours
cable_x       = 16;    // centre of the U cut in the bottom edge of the back panel (X)
cable_tie_y   = 13.5;  // centre of the tie that holds the cable to the panel (Y)
plug_l        = 22;    // hard part of the plug, from the socket face to where the cable can bend

// ============================================================================
// GPS (GY-NEO6MV2 board with a 25 x 25 mm patch antenna). The antenna sits in
// a pocket in the back panel. The GPS board goes on four posts right on top
// of the antenna, so the board holds the antenna down. A pin on each post goes
// up through a board hole and sticks out past the board. Melt each tip with a
// soldering iron so it spreads over the hole, the same as the Nano pins.
// ============================================================================

gps_board_l = 36;
gps_board_w = 26;
gps_hole_dx = 31;     // board hole spacing, from the v1 OpenSCAD source
gps_hole_dy = 20.6;
gps_post_d  = 5.5;
gps_hole_d  = 3.0;    // board hole size, measure yours
gps_pin_d   = 2.5;    // pins that go up through the board holes
gps_pin_tip = 2.0;    // how far a pin sticks out past the board, to melt over
gps_x       = 120;    // centre of the antenna and the GPS board (X)

ant_size    = 25;
ant_h       = 8;      // antenna thickness with its foam pad, measured about 8 mm. Sets the post height.
ant_clear   = 0.6;
ant_wall    = 1.6;
ant_skin    = 1.2;    // lip on the outside of the panel that the antenna face sits on
ant_hole    = ant_size - 2;   // window in the lip, so the antenna face shows
ant_hole_r  = 1.5;    // corner radius of the window

// ============================================================================
// VENTS AND FEET
// ============================================================================

// Vents are only on the bottom wall and the back panel, so the top stays clean.
vent_w     = 1.5;
vent_len   = 14;
vent_pitch = 3.5;
vent_count = 8;
vent_group_offset = 36;   // group centre from the case centre (X)
panel_vent_count = 7;     // vents in the back panel
panel_vent_x  = 45.5;     // centre of the back panel vents (X)
panel_vent_y  = [case_w / 2 - 5, case_w / 2 + 5];   // bottom and top of the back panel vents (Y), centred on the panel height
foot_x     = [24, 126];   // clear of the cable notch at the back bottom edge
foot_w     = 3;
foot_h     = 1.5;         // foot height at the back. With tilt the front of each foot is higher.

// ============================================================================
// WALL MOUNT (two keyhole slots in the back panel)
// ============================================================================

wall_mount = false;       // true adds the keyholes and the engraved spacing
key_x      = [26, 96];    // keyhole centres (X). The spacing is engraved on the back.
key_y      = 29;          // centre of the big hole (Y)
key_drop   = 8;           // the clock slides down this far onto the screws
key_head_d = 9;           // big hole, fits screw heads up to 8.5 mm
key_shank_w = 4.5;        // slot, fits screws up to 4.4 mm
key_lip    = 1.6;         // plastic in front of the screw head
label_size = 6;           // engraved text size. Bold at this size keeps every stroke 0.9 mm or wider, fine for a 0.4 mm nozzle.
label_x    = 46;          // centre of the text (X), between the left keyhole and the board tie grooves
label_d    = first_layer + 3 * layer;   // engraving depth, 4 layers

// ============================================================================
// DERIVED VALUES
// ============================================================================

cx      = case_l / 2;
cy      = case_w / 2;
seat_z  = case_d - panel_t;                  // inner face of the back panel
hook_z  = skin_t + led_h + hook_gap;         // underside of the snap hooks
hook_top = hook_z + 0.4 + hook;
pocket_x0 = cx - pocket_l / 2;

board_low = seat_z - board_rib_h - board_pcb - board_top_h;   // lowest point of the board and its parts
plug_end = board_x0 - usb_over - plug_l;            // where the cable can start to bend
tie_cx   = [for (t = tie_pos) board_x0 + t];
rib_cx   = [for (r = rib_pos) board_x0 + r];
notch_w  = cable_d + 1;                             // width of the U cut
notch_y  = wall + notch_w / 2;                      // centre of the round end of the U cut
cable_tie_dx = notch_w / 2 + 1.5 + tie_slot_w / 2; // cable tie slot centre from cable_x

nb_x1    = board_x0 + board_l;                  // far end of the board
nb_top   = seat_z - board_rib_h - board_pcb;    // top face of the board (Z)
nb_holes = [for (sx = [0, 1], sy = [-1, 1])
            [board_x0 + (board_l - nh_dx) / 2 + sx * nh_dx, cy + sy * nh_dy / 2, sx]];
frame_x0 = board_x0 - frame_gap - frame_t;
frame_x1 = nb_x1 + frame_gap + frame_t;
frame_hy = board_w / 2 + frame_gap + frame_t;   // half height of the frame (Y)
clip_x   = nb_x1 + clip_gap;                    // inner face of the clip
clip_pocket = clip_t0 + 2 * 0.6;                // pocket round the clip root (X)
nb_end   = mount == "ties" ? 0 : max(frame_x1, clip_x - 0.6 + clip_pocket);   // far end of the frame and the clip

ant_in     = ant_size + ant_clear;
ant_back_z = case_d - ant_skin - ant_h;            // back of the antenna = underside of the GPS board
gps_low    = ant_back_z - 1.6 - 3.5;               // board plus tallest part
led_back   = skin_t + led_h;

// Front edge profile: a 45 degree chamfer from the front face, then a round
// up to front_r. Returns how far the outside is set in at depth z.
front_z1 = front_r * (1 - 1 / sqrt(2));
function front_inset(z) =
  z <= front_z1 ? 2 * front_z1 - z
                : front_r - sqrt(front_r * front_r - (front_r - z) * (front_r - z));

function boss_pos() = [
  [boss_xy, boss_xy], [case_l - boss_xy, boss_xy],
  [boss_xy, case_w - boss_xy], [case_l - boss_xy, case_w - boss_xy]
];

// ============================================================================
// FIT CHECKS
// ============================================================================

assert(boss_xy + boss_d / 2 < pocket_x0, "corner posts hit the LED pocket");
assert(board_low - led_back >= 6, "less than 6 mm of wire space under the board");
assert(gps_low - led_back >= 6, "less than 6 mm of wire space under the GPS board");
assert(hook_top < board_low - 3, "snap hooks too close to the board");
assert(plug_end - cable_x >= 10, "no room for the USB plug and the cable bend, move board_x0 or cable_x");
assert(board_x0 + board_l < gps_x - gps_board_l / 2 - 2, "board hits the GPS board");
if (mount == "ties") {
  assert(cy - slot_y - tie_slot_w > wall + 0.5, "board tie slots are outside the case cavity");
  assert(slot_y >= board_w / 2 + 0.5, "board tie slots are under the board");
  assert(max(tie_cx) + tie_gap_w / 2 < gps_x - gps_hole_dx / 2 - gps_post_d / 2 - 1, "board tie slot hits a GPS post");
  assert(min(rib_pos) - rib_w / 2 >= 0 && max(rib_pos) + rib_w / 2 <= board_l, "a rib sticks out past the board end");
  assert(min(tie_pos) - tie_gap_w / 2 >= -1 && max(tie_pos) + tie_gap_w / 2 <= board_l + 1, "a tie misses the board");
  assert(panel_vent_x + (panel_vent_count - 1) / 2 * vent_pitch + vent_w < min(tie_cx) - tie_gap_w / 2 - 1, "back panel vents hit a board tie slot");
} else {
  assert(nb_end < gps_x - gps_hole_dx / 2 - gps_post_d / 2 - 0.5, "Nano frame or clip hits a GPS post");
  assert(nb_end < gps_x - ant_in / 2 - ant_wall - 0.5, "Nano frame or clip hits the antenna walls");
  assert(frame_hy < case_w / 2 - wall - 0.5, "Nano frame is outside the case cavity");
  assert(usb_gap_w / 2 < nh_dy / 2 - npost_d / 2 + 0.2, "USB gap cuts into the corner posts");
  assert(npin_d < nh_d - 0.2, "pins too thick for the corner holes");
  assert(nb_top - lip_t - hold_gap > board_low - 0.01, "lips stick up past the tallest board part");
  assert(clip_x + clip_t0 + 0.6 < gps_x - gps_board_l / 2, "clip is under the GPS board");
}
assert(cable_x - notch_w / 2 > boss_xy + boss_d / 2 + 0.5, "U cut hits a corner post");
assert(min([for (f = foot_x) abs(f - cable_x)]) > foot_w / 2 + notch_w / 2 + 1, "a foot is in the way of the cable notch");
assert(front_r < corner_r, "front_r must be smaller than corner_r");
if (wall_mount && mount != "ties")
  assert(max(key_x) + (key_head_d + 0.4) / 2 < frame_x0 - 0.5, "a keyhole hits the Nano frame, turn wall_mount off");
if (wall_mount && mount == "ties") {
  assert(min([for (x = key_x, r = rib_cx) abs(x - r)]) > (key_head_d + 0.4) / 2 + rib_w / 2 + 0.5, "a keyhole hits a board rib");
  assert(min([for (x = key_x, t = tie_cx) abs(x - t)]) > (key_head_d + 0.4) / 2 + tie_gap_w / 2 + 0.5, "a keyhole hits a board tie slot");
  assert(max(key_x) + (key_head_d + 0.4) / 2 < gps_x - gps_hole_dx / 2 - gps_post_d / 2 - 0.5, "a keyhole hits a GPS post");
  assert(key_y + key_drop + (key_head_d + 0.4) / 2 < case_w - wall, "a keyhole runs into the top wall");
  assert(panel_vent_x - (panel_vent_count - 1) / 2 * vent_pitch - vent_w > key_x[0] + (key_head_d + 0.4) / 2 + 1, "back panel vents hit the left keyhole");
  assert(panel_vent_y[1] < key_y + key_drop - 2.5 - label_size - 1, "back panel vents run into the engraved label");
}
assert(cable_tie_y - tie_gap_w / 2 > boss_xy + boss_d / 2 + 0.5, "cable tie slot hits a corner post");
assert(cable_tie_y - tie_gap_w / 2 > notch_y + notch_w / 2 + 1, "cable tie slot runs into the U cut");
assert(cable_x + cable_tie_dx + tie_slot_w / 2 < plug_end, "cable tie slot is under the USB plug");
assert(ant_h > panel_t - ant_skin + 1, "antenna too thin for the pocket, lower ant_skin or panel_t");
assert(ant_hole < ant_size - 1, "antenna window must be smaller than the antenna");
assert(gps_pin_d < gps_hole_d - 0.2, "GPS pins too thick for the board holes");
assert(gps_post_d > gps_hole_d + 1.5, "GPS posts too thin, the board would slip down over them");
assert(gps_hole_dx / 2 - gps_pin_d / 2 >= ant_in / 2 + 0.8, "GPS pins break into the antenna pocket");
assert(ant_back_z - 1.6 - gps_pin_tip - led_back >= 6, "GPS pin tips too close to the LED module");
assert(norm([case_l - boss_xy - (gps_x + gps_board_l / 2), case_w - boss_xy - (cy + gps_board_w / 2)]) > boss_d / 2 + 1, "GPS board hits a corner post");
assert(gps_x + gps_board_l / 2 < case_l - wall - 1, "GPS board hits the end wall");
assert(wall - recess_w - 1.2 > 0, "wall too thin for the recess");
assert(finger_z0 > bezel_t + 0.8, "hook arm slot runs into the black band");
assert(finger_y - finger_w / 2 >= 6.5, "hook arms hit the LED end pads");
assert(norm([pocket_x0 - finger_t - boss_xy, cy - finger_y - finger_w / 2 - boss_xy]) > boss_d / 2 + 0.5, "hook arms hit the corner posts");
assert(pocket_x0 - finger_t - finger_rib_b > wall + 0.5, "hook rib runs into the end wall");
assert(finger_rib_h <= 5 && finger_rib_b <= 1.5, "hook rib too big, the arm gets too stiff to snap in");
if (lock_tabs_on) {
  assert(floor_t + finger_rib_h < lock_z - 0.5, "lock tab hits the hook rib");
  assert(lock_w <= finger_w, "lock tab wider than the hook arm");
  assert(norm([boss_xy - (wall + 0.5), cy - finger_y - lock_w / 2 - boss_xy]) > boss_d / 2 + 0.5
         || cy - finger_y - lock_w / 2 > boss_xy + boss_d / 2 + 0.5, "lock tab hits a corner post");
  assert(cable_x - cable_tie_dx - tie_slot_w / 2 > pocket_x0 - finger_t1 - lock_gap + 0.8, "lock tab hits the cable tie slot");
  assert(case_l - pocket_x0 + finger_t1 + lock_gap > gps_x + gps_hole_dx / 2 + gps_post_d / 2 + 1, "lock tab hits a GPS post");
}
assert(csk_h < panel_t - 1.5, "countersink leaves too little straight hole in the panel");
assert(csk_d / 2 < boss_xy - (wall - recess_w) - panel_gap - 1, "countersink too close to the panel edge");

// ============================================================================
// HELPERS
// ============================================================================

// Rounded rectangle from [0, 0] to [l, w].
module rrect(l, w, r) {
  translate([r, r]) offset(r = r) square([l - 2 * r, w - 2 * r]);
}

// Rounded rectangle centred on the origin.
module rrect_c(l, w, r) {
  translate([-l / 2, -w / 2]) rrect(l, w, r);
}

module recess2d() { offset(r = -recess_w) rrect(case_l, case_w, corner_r); }
module panel2d()  { offset(delta = -panel_gap) recess2d(); }

// ============================================================================
// CASE
// ============================================================================

module case_outer() {
  n = $preview ? 6 : 16;
  zs = concat([0, front_z1], [for (i = [1 : n]) front_z1 + (front_r - front_z1) * i / n]);
  hull() {
    for (z = zs) {
      d = front_inset(z);
      translate([d, d, z]) linear_extrude(eps) rrect(case_l - 2 * d, case_w - 2 * d, corner_r - d);
    }
    translate([0, 0, front_r]) linear_extrude(case_d - front_r) rrect(case_l, case_w, corner_r);
  }
}

module vent_slot() {
  rotate([-90, 0, 0]) linear_extrude(wall + 2) hull() {
    translate([0,  (vent_len - vent_w) / 2]) circle(d = vent_w);
    translate([0, -(vent_len - vent_w) / 2]) circle(d = vent_w);
  }
}

module vents() {
  zc = (floor_t + seat_z) / 2;
  for (g = [-1, 1], i = [0 : vent_count - 1]) {
    x = cx + g * vent_group_offset + (i - (vent_count - 1) / 2) * vent_pitch;
    translate([x, -1, zc]) vent_slot();
  }
}

module corner_bosses() {
  h = seat_z - floor_t + eps;
  tie = boss_xy - wall + 0.5;   // block that ties the post into the corner
  for (p = boss_pos()) {
    sx = p[0] < cx ? -1 : 1;
    sy = p[1] < cy ? -1 : 1;
    translate([p[0], p[1], floor_t - eps]) hull() {
      cylinder(d = boss_d, h = h);
      translate([sx > 0 ? 0 : -tie, sy > 0 ? 0 : -tie, 0]) cube([tie, tie, h]);
    }
  }
}

module boss_pilots() {
  for (p = boss_pos()) translate([p[0], p[1], 0]) {
    translate([0, 0, seat_z - pilot_depth]) cylinder(d = screw_pilot_d, h = pilot_depth + 1);
    translate([0, 0, seat_z - 0.5]) cylinder(d1 = screw_pilot_d, d2 = screw_pilot_d + 0.8, h = 0.5 + eps);
  }
}

// One snap hook. Local X = 0 is the pocket end, the hook points to +X. The
// arm gets thinner towards the hook, so the bend is spread over the arm. A
// solid rib behind the root makes the root stronger.
function finger_back(z) = -finger_t + (finger_t - finger_t1) * (z - finger_z0) / (hook_top - finger_z0);
module snap_finger() {
  rotate([90, 0, 0]) linear_extrude(finger_w, center = true) {
    polygon([[-finger_t, finger_z0 - eps], [0, finger_z0 - eps], [0, hook_z], [hook, hook_z],
             [hook, hook_z + 0.4], [0, hook_top], [-finger_t1, hook_top]]);
    if (finger_rib_h > 0)
      polygon([[finger_back(floor_t + finger_rib_h) + 0.3, floor_t + finger_rib_h],
               [-finger_t - finger_rib_b, floor_t - eps], [-finger_t - finger_rib_b, floor_t - 0.5],
               [-finger_t + 0.3, floor_t - 0.5]]);
  }
}

// With no rib: slot round the root of each hook arm, cut into the front plate.
module finger_slots() {
  for (s = [-1, 1], e = [0, 1])
    translate([e == 0 ? pocket_x0 : case_l - pocket_x0, cy + s * finger_y, 0]) mirror([e, 0, 0])
      translate([-finger_t - finger_slot, -finger_w / 2 - finger_slot, finger_z0])
        cube([finger_t + finger_slot + eps, finger_w + 2 * finger_slot, floor_t - finger_z0 + eps]);
}

module snap_fingers() {
  for (s = [-1, 1]) {
    translate([pocket_x0, cy + s * finger_y, 0]) snap_finger();
    translate([case_l - pocket_x0, cy + s * finger_y, 0]) mirror([1, 0, 0]) snap_finger();
  }
}

// Feet on the bottom wall. Each foot starts and ends with a 45 degree slope,
// so it prints without supports. With tilt the bottom of the foot is a wedge
// that leans the clock back by that angle.
module feet() {
  z0 = 3;                      // front end of the foot
  z1 = case_d - 3;             // back end of the foot
  zb = z1 - foot_h;            // where the back slope meets the bottom
  t  = tan(tilt);
  zc = (z0 + foot_h + zb * t) / (1 + t);   // where the front slope meets the bottom
  ec = zc - z0;                            // foot height there
  for (fx = foot_x)
    translate([fx - foot_w / 2, 0, 0]) rotate([90, 0, 90]) linear_extrude(foot_w)
      polygon([[0.5, z0], [0, z0], [-ec, zc], [-foot_h, zb], [0, z1], [0.5, z1]]);
}

// Notch in the back bottom edge, under the U cut in the back panel. On a wall
// the USB cable goes down through it, so the clock sits flat on the wall.
module cable_notch() {
  translate([cable_x - notch_w / 2, -1, seat_z - 1]) cube([notch_w, wall + 1 + eps, panel_t + 2]);
}

// The whole case as one solid. The colour parts are cut from this.
module case_full() {
  difference() {
    union() {
      difference() {
        case_outer();
        translate([wall, wall, floor_t]) cube([case_l - 2 * wall, case_w - 2 * wall, case_d]);
        translate([cx - pocket_l / 2, cy - pocket_w / 2, skin_t]) cube([pocket_l, pocket_w, floor_t]);
        translate([0, 0, seat_z]) linear_extrude(case_d) recess2d();
        vents();
        cable_notch();
        if (finger_rib_h <= 0) finger_slots();
      }
      corner_bosses();
      snap_fingers();
      feet();
    }
    boss_pilots();
  }
}

module window_prism() {
  translate([cx - window_l / 2, cy - window_w / 2, -1]) cube([window_l, window_w, skin_t + 1]);
}

// Outline of the black band, from the front face to bezel_t.
module band_prism() {
  translate([cx, cy, -1]) linear_extrude(bezel_t + 1)
    rrect_c(window_l + 2 * bezel_w, window_w + 2 * bezel_w, bezel_r);
}

module case_body()   { difference()   { case_full(); band_prism(); } }
module case_bezel()  { difference()   { intersection() { case_full(); band_prism(); } window_prism(); } }
module case_window() { intersection() { case_full(); window_prism(); } }

// ============================================================================
// BACK PANEL (modelled in case coordinates, features point to -Z)
// ============================================================================

// Low ribs the board rests on, so the solder joints and parts under it stay
// off the panel.
module board_ribs() {
  for (x = rib_cx)
    translate([x - rib_w / 2, cy - slot_y + 1, seat_z - board_rib_h])
      cube([rib_w, 2 * slot_y - 2, board_rib_h + eps]);
}

// For each board tie: two slots through the panel, just outside the board,
// joined by a groove on the outside face.
module board_tie_slots() {
  for (x = tie_cx) {
    for (s = [-1, 1])
      translate([x - tie_gap_w / 2, s > 0 ? cy + slot_y : cy - slot_y - tie_slot_w, seat_z - 1])
        cube([tie_gap_w, tie_slot_w, panel_t + 2]);
    translate([x - tie_gap_w / 2, cy - slot_y - tie_slot_w, case_d - tie_groove_d])
      cube([tie_gap_w, 2 * (slot_y + tie_slot_w), tie_groove_d + 1]);
  }
}

// U cut in the bottom edge of the panel for the USB cable. It is open at the
// edge, so the cable goes in with the plug already in the board. The case
// wall closes the open side when the panel is on. The outer edge has a
// small chamfer so it does not cut the cable.
module u_cut2d(grow = 0) {
  offset(delta = grow) hull() {
    translate([cable_x, notch_y]) circle(d = notch_w);
    translate([cable_x - notch_w / 2, -1]) square([notch_w, notch_y + 1]);
  }
}

module usb_cut() {
  c = 0.6;
  translate([0, 0, seat_z - 1]) linear_extrude(panel_t + 2) u_cut2d();
  hull() {
    translate([0, 0, case_d - c]) linear_extrude(eps) u_cut2d();
    translate([0, 0, case_d]) linear_extrude(eps) u_cut2d(c);
  }
}

// Two slots across the cable path just above the U cut, joined by a groove
// on the outside. A tie through them holds the cable to the panel, so a pull
// on the cable does not reach the USB socket.
module cable_tie_slots() {
  for (s = [-1, 1])
    translate([cable_x + s * cable_tie_dx - tie_slot_w / 2, cable_tie_y - tie_gap_w / 2, seat_z - 1])
      cube([tie_slot_w, tie_gap_w, panel_t + 2]);
  translate([cable_x - cable_tie_dx - tie_slot_w / 2, cable_tie_y - tie_gap_w / 2, case_d - tie_groove_d])
    cube([2 * cable_tie_dx + tie_slot_w, tie_gap_w, tie_groove_d + 1]);
}

// GPS posts. Their tops are level with the back of the antenna, so the board
// sits on the posts and on the antenna. A pin on each post goes up through the
// board hole and sticks out past the board, to melt over.
module gps_posts() {
  for (dx = [-1, 1], dy = [-1, 1])
    translate([gps_x + dx * gps_hole_dx / 2, cy + dy * gps_hole_dy / 2, 0]) {
      translate([0, 0, ant_back_z]) cylinder(d = gps_post_d, h = seat_z - ant_back_z + eps);
      translate([0, 0, ant_back_z - 1.6 - gps_pin_tip]) cylinder(d = gps_pin_d, h = 1.6 + gps_pin_tip + eps);
    }
}

// Low walls round the antenna. They stop 1 mm short of the GPS board.
module antenna_walls() {
  o = ant_in + 2 * ant_wall;
  z0 = ant_back_z + 1;
  translate([gps_x - o / 2, cy - o / 2, z0]) cube([o, o, seat_z - z0 + eps]);
}

module antenna_pocket() {
  z0 = ant_back_z - 2;
  translate([gps_x - ant_in / 2, cy - ant_in / 2, z0])
    cube([ant_in, ant_in, case_d - ant_skin - z0]);
  // window in the lip, with a small chamfer on the outside edge
  c = 0.6;
  translate([gps_x, cy, case_d - ant_skin - 1]) linear_extrude(ant_skin + 2) rrect_c(ant_hole, ant_hole, ant_hole_r);
  hull() {
    translate([gps_x, cy, case_d - c]) linear_extrude(eps) rrect_c(ant_hole, ant_hole, ant_hole_r);
    translate([gps_x, cy, case_d]) linear_extrude(eps) rrect_c(ant_hole + 2 * c, ant_hole + 2 * c, ant_hole_r + c);
  }
  // gap in the top wall for the antenna cable
  translate([gps_x - 4, cy + ant_in / 2 - 1, z0]) cube([8, ant_wall + 2, seat_z - z0 + eps]);
}

// Keyhole slots for the wall mount. The outer lip has the keyhole shape. Behind
// it a wider channel, open to the inside, lets the screw head slide.
module keyholes() {
  for (x = key_x) {
    translate([0, 0, case_d - key_lip - eps]) linear_extrude(key_lip + 1) {
      translate([x, key_y]) circle(d = key_head_d);
      hull() {
        translate([x, key_y]) circle(d = key_shank_w);
        translate([x, key_y + key_drop]) circle(d = key_shank_w);
      }
    }
    translate([0, 0, seat_z - 1]) linear_extrude(panel_t - key_lip + 1) hull() {
      translate([x, key_y]) circle(d = key_head_d + 0.4);
      translate([x, key_y + key_drop]) circle(d = key_head_d + 0.4);
    }
  }
}

// Engraved on the outside: an arrow line from screw to screw and the spacing,
// so the wall holes are easy to mark.
module key_label() {
  y  = key_y + key_drop;               // where the screws end up
  x0 = key_x[0] + key_shank_w / 2 + 0.8;
  x1 = key_x[1] - key_shank_w / 2 - 0.8;
  a  = 3;                              // arrow head length
  translate([0, 0, case_d - label_d]) linear_extrude(label_d + 1) {
    translate([x0 + a - 0.5, y - 0.6]) square([x1 - x0 - 2 * a + 1, 1.2]);
    polygon([[x0, y], [x0 + a, y + 1.6], [x0 + a, y - 1.6]]);
    polygon([[x1, y], [x1 - a, y + 1.6], [x1 - a, y - 1.6]]);
    translate([label_x, y - 2.5 - label_size])
      text(str(key_x[1] - key_x[0], " mm"), size = label_size, font = "Liberation Sans:style=Bold", halign = "center");
  }
}

// Snug frame, corner posts and pins for the headerless Nano.
module nano_frame() {
  zf = mount == "clip" ? nb_top - hold_gap - lip_t : nb_top;   // top of the USB end pieces
  // side walls
  for (s = [-1, 1])
    translate([frame_x0, s > 0 ? cy + board_w / 2 + frame_gap : cy - frame_hy, nb_top])
      cube([frame_x1 - frame_x0, frame_t, seat_z - nb_top + eps]);
  // far end wall. With the clip it has a gap for the clip pocket.
  if (mount == "stake")
    translate([nb_x1 + frame_gap, cy - frame_hy, nb_top]) cube([frame_t, 2 * frame_hy, seat_z - nb_top + eps]);
  else
    for (s = [-1, 1]) {
      y0 = clip_w / 2 + 0.6 + 0.4;
      translate([nb_x1 + frame_gap, s > 0 ? cy + y0 : cy - frame_hy, nb_top]) cube([frame_t, frame_hy - y0, seat_z - nb_top + eps]);
    }
  // USB end pieces, either side of the plug. With the clip they carry the lips.
  for (s = [-1, 1]) {
    y0 = s > 0 ? cy + usb_gap_w / 2 : cy - frame_hy;
    translate([frame_x0, y0, zf]) cube([frame_t, frame_hy - usb_gap_w / 2, seat_z - zf + eps]);
    if (mount == "clip")
      translate([frame_x0, y0, zf]) cube([frame_t + frame_gap + lip_over, frame_hy - usb_gap_w / 2, lip_t]);
  }
  // posts and pins
  for (h = nb_holes) translate([h[0], h[1], 0]) {
    translate([0, 0, nb_top + board_pcb]) cylinder(d = npost_d, h = board_rib_h + eps);
    if (mount == "stake")
      translate([0, 0, nb_top - stake_tip]) cylinder(d = npin_d, h = board_pcb + stake_tip + eps);
    if (mount == "clip" && h[2] == 1)
      translate([0, 0, nb_top + 0.2]) cylinder(d = npin_d, h = board_pcb - 0.2 + eps);
  }
}

// Pocket round the clip root, so the clip starts deep in the panel.
module nano_clip_pocket() {
  translate([clip_x - 0.6, cy - clip_w / 2 - 0.6, seat_z - 1])
    cube([clip_pocket, clip_w + 1.2, panel_t - clip_skin + 1]);
}

// Wide snap clip at the far end of the Nano. It is thick at the root and
// thinner at the hook, and the hook has a 45 degree lead-in.
module nano_clip() {
  z_root = case_d - clip_skin;
  z_hook = nb_top - hold_gap;              // underside of the hook
  tip    = nb_x1 - clip_hook;
  z_top  = z_hook - 0.6 - (clip_x - tip);  // top of the lead-in
  translate([0, cy + clip_w / 2, 0]) rotate([90, 0, 0]) linear_extrude(clip_w)
    polygon([[clip_x, z_root + eps], [clip_x + clip_t0, z_root + eps], [clip_x + clip_t1, z_top],
             [clip_x, z_top], [tip, z_hook - 0.6], [tip, z_hook], [clip_x, z_hook]]);
}

// Lock tabs behind the four LED hook arms. The inside face follows the back of
// the arm with a small gap, and the end has a chamfer that pushes the arm
// back into place if it leans out.
module lock_tabs() {
  function xi(z) = pocket_x0 + finger_back(z) - lock_gap;
  for (s = [-1, 1], e = [0, 1])
    translate([e == 0 ? 0 : case_l, cy + s * finger_y, 0]) mirror([e, 0, 0])
      rotate([90, 0, 0]) linear_extrude(lock_w, center = true)
        polygon([[wall + 0.5, seat_z + eps], [wall + 0.5, lock_z], [xi(lock_z) - 1, lock_z],
                 [xi(lock_z + 1), lock_z + 1], [xi(hook_top), hook_top], [xi(hook_top), seat_z + eps]]);
}

// Vent slots in the back panel. With the Nano frame, vents under the frame
// are left out.
function vent_clear(x) = mount == "ties" || x + vent_w / 2 < frame_x0 - 0.8;
module panel_vents() {
  for (i = [0 : panel_vent_count - 1])
    if (vent_clear(panel_vent_x + (i - (panel_vent_count - 1) / 2) * vent_pitch))
    translate([panel_vent_x + (i - (panel_vent_count - 1) / 2) * vent_pitch, 0, seat_z - 1])
      linear_extrude(panel_t + 2) hull() {
        translate([0, panel_vent_y[0] + vent_w / 2]) circle(d = vent_w);
        translate([0, panel_vent_y[1] - vent_w / 2]) circle(d = vent_w);
      }
}

module back_panel() {
  difference() {
    union() {
      translate([0, 0, seat_z]) linear_extrude(panel_t) panel2d();
      board_ribs();
      gps_posts();
      antenna_walls();
      if (lock_tabs_on) lock_tabs();
      if (mount != "ties") nano_frame();
    }
    for (p = boss_pos()) translate([p[0], p[1], 0]) {
      translate([0, 0, seat_z - 1]) cylinder(d = screw_clear_d, h = panel_t + 2);
      translate([0, 0, case_d - csk_h]) cylinder(d1 = screw_clear_d, d2 = csk_d, h = csk_h + eps);
      translate([0, 0, case_d]) cylinder(d = csk_d, h = 1);
    }
    board_tie_slots();
    usb_cut();
    cable_tie_slots();
    if (wall_mount) {
      keyholes();
      key_label();
    }
    panel_vents();
    antenna_pocket();
    if (mount == "clip") nano_clip_pocket();
  }
  if (mount == "clip") nano_clip();
}

// Back panel turned over for printing: outside face on the bed.
module back_panel_print() {
  translate([0, case_w, case_d]) rotate([180, 0, 0]) back_panel();
}

// ============================================================================
// DUMMY PARTS (preview only, used to check the fit)
// ============================================================================

module dummies(led = true) {
  sock_h = 3;
  sock_z = seat_z - board_rib_h - board_pcb - sock_h / 2;
  // LED module
  if (led) color("dimgray", 0.9) translate([cx - led_l / 2, cy - led_w / 2, skin_t]) cube([led_l, led_w, led_h]);
  // board and its USB socket
  color("teal", 0.9) translate([board_x0, cy - board_w / 2, seat_z - board_rib_h - board_pcb]) cube([board_l, board_w, board_pcb]);
  color("silver") translate([board_x0 - usb_over, cy - 4, sock_z - sock_h / 2]) cube([7, 8, sock_h]);
  // USB plug and cable, out through the U cut
  color("black") {
    translate([plug_end, cy - 6, sock_z - 4]) cube([plug_l, 12, 8]);
    pts = [[plug_end, cy, sock_z], [cable_x + 7, cy - 3, sock_z + 1], [cable_x, cable_tie_y + 4, seat_z - cable_d / 2],
           [cable_x, notch_y, seat_z - cable_d / 2], [cable_x, notch_y, case_d + 3], [cable_x, notch_y - 12, case_d + 6]];
    for (i = [0 : len(pts) - 2]) hull() {
      translate(pts[i]) sphere(d = cable_d);
      translate(pts[i + 1]) sphere(d = cable_d);
    }
  }
  // antenna in its pocket, GPS board on top of it
  color("gold") translate([gps_x - ant_size / 2, cy - ant_size / 2, ant_back_z]) cube([ant_size, ant_size, ant_h]);
  color("royalblue", 0.9) translate([gps_x - gps_board_l / 2, cy - gps_board_w / 2, ant_back_z - 1.6]) cube([gps_board_l, gps_board_w, 1.6]);
}

// ============================================================================
// OUTPUT
// ============================================================================

grey  = [0.55, 0.55, 0.55];
black = [0.12, 0.12, 0.12];

if (part == "case_body")   case_body();
if (part == "case_bezel")  case_bezel();
if (part == "case_window") case_window();
if (part == "back_panel")  back_panel_print();
if (part == "case") {
  color(grey) case_body();
  color(black) case_bezel();
  color(grey) case_window();
}
if (part == "closed") {
  color(grey) case_body();
  color(black) case_bezel();
  color(grey) case_window();
  color([0.7, 0.7, 0.7]) back_panel();
}
if (part == "assembly") {
  color(grey) case_body();
  color(black) case_bezel();
  color(grey) case_window();
  color([0.7, 0.7, 0.7]) translate([0, 0, 25]) back_panel();
}
// Side view standing on a table, for the README picture.
if (part == "side_view") {
  t = tan(tilt);
  zc = (3 + foot_h + (case_d - 3 - foot_h) * t) / (1 + t);
  ground = -(zc - 3) * cos(tilt) - zc * sin(tilt);   // lowest point of the feet after the tilt
  rotate([90, 0, 0]) {
    rotate([tilt, 0, 0]) {
      color(grey) case_body();
      color(black) case_bezel();
      color(grey) case_window();
      color([0.7, 0.7, 0.7]) back_panel();
    }
    color([0.85, 0.8, 0.7]) translate([-5, ground - 3, -25]) cube([case_l + 10, 3, 80]);
  }
}
if (part == "panel_view") {
  color([0.75, 0.75, 0.75]) back_panel();
  dummies(led = false);
}
if (part == "section") {
  difference() {
    union() {
      color(grey) case_body();
      color(black) case_bezel();
      color(grey) case_window();
      color([0.7, 0.7, 0.7]) back_panel();
      dummies();
    }
    translate([-1, cy, -1]) cube([case_l + 2, case_w, case_d + 2]);
  }
}
