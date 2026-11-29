// Mouse flight: War Thunder-style mouse aim in flight (mouse_flight.h).
//
// After Brian Hernandez's MouseFlight (github.com/brihernandez/MouseFlight, MIT License,
// Copyright (c) 2018 Brian Hernandez), which this follows closely:
// - The mouse turns an aim direction (MouseFlight's MouseAim) about the camera's right and up
//   axes, so moving the mouse moves the aim the way it moves on the screen in any attitude, also
//   straight up or down and over the top (no heading / pitch angles, no pole).
// - The camera rig looks along the aim, catching up with it (camSmoothSpeed 5, frame-rate
//   independent damping); its up is the horizon's unless it looks nearly straight up or down,
//   where it keeps its own (MouseFlightController.RotateRig), eased here so it never snaps.
// - The craft's nose is the boresight; an autopilot turns it onto the aim (MouseFlight's
//   Plane.RunAutopilot), in the game's own axes as measured (below). The HUD shows both: the
//   flight reticle's outer ring is the mouse aim (MouseFlight's mouse marker), its small ring and
//   side lines the boresight.
// - C held freezes the aim while the mouse looks around (MouseFlight's free look); let go and
//   the camera turns back to the aim.
//
// The game's frame: the craft's matrix (craft +0x84) and the camera's (the matrix CameraSetup is
// given) are rows left, up, forward, then the position; y is height (row 0 points left: x is left
// in this game).
//
// The game's controls, read from its code (the player's controls 0x7FC32440, the craft's update
// 0x7FC36D38 and their helpers; constants from the disc image) and checked against measurement
// (R2_MOUSEFLIGHT_STEPTEST, kTurnCurve):
// - The stick is answered two frames on, at once: a rate per axis, linear to 0.8 of its travel (58
//   of 72 units), then steep to the maximum (71.7 deg/s left / right, 58 up / down). 1 - 3 units
//   (4 up / down) turn nothing. With both axes off centre the game first stretches the stick's
//   octagon to a square (gateUnshape), so diagonals are stronger than their parts.
// - Which way each axis turns the nose depends on the craft's attitude (controlAxes): upright, up /
//   down is pure elevation and left / right pure heading, whatever the bank; upside down, with a
//   steep nose, or while it rolls (Z) they turn about the craft's own axes, and left / right flips.
// - The bank in a turn is the game's own: it rolls toward the stick's side while turning (and
//   turns at 0.6 - 0.8 of the rate while the bank is still on the other side) - to an angle set by
//   left / right with up / down below half, on to 60 degrees past half - and holds it for any stick
//   at all. With the stick exactly at rest the game rolls back level by itself, starting at twice
//   the bank per second in one frame.
// - Z with the stick rolls freely: at the turn's response to left / right, times 1 to 3 over the
//   first half second Z is held; no turn meanwhile, and up / down about the craft's own axis.
// - The game's responses jump at several lines: half of the stick's up / down (the turn's axis
//   with a steep nose as sent, the banking as corrected), 42 degrees of elevation (its all-local
//   mode), 60 degrees of bank.
// - Before the craft is turned by its rates, the craft's update runs them through a limiter
//   (0x7FC361D4, craft vtable +0x218) with limits from the craft's settings: the pitch rate is
//   dropped whole for a frame in which the nose's elevation (craft +0x440) is at a limit (+0x38
//   below, +0x3C above) and the rate goes further that way; the roll rate likewise at the bank's
//   limits (+0x48 / +0x4C; not while the game rolls the craft with Z, nor upside down or with a
//   steep nose). The limits, from a flight's log (the line written when the autopilot engages):
//   the fighters pitch -360 .. 360 (none) and bank -60 .. 60; the snowspeeder pitch -35 .. 35 and
//   bank -35 .. 35. (Version 30 put the pitch rate back where this limiter had dropped it, on the
//   belief that the fighters had a pitch limit. They have none, and the snowspeeder flew past its
//   own with W / S held, to 42 degrees. Gone in version 31: the game's limits stand.)
// So the autopilot asks for a motion of the nose (to the aim, plus the keys, through kInertia: the
// game has no inertia of its own, so without it the nose snaps with every move of the mouse), turns
// it into pull and turn rates with the game's axes as they will be two frames on, then into stick
// units through the measured response and the gate's inverse; what is too small for the stick goes
// out a frame at a time. It keeps to one side of each of the game's lines until what is asked is
// clearly on the other (crossing back and forth shook the craft). Every roll that is not the
// turn's own banking it flies itself with Z and a part of the stick, its rate led up and down:
// A / D, back upright when left upside down, and back level once the nose has settled. The stick
// never rests. (Before the code was read, twelve versions guessed at this from outside: each fixed
// one thing and broke another.)
// From version 31 (first tried as the branch mouse-flight-wt-bank) the bank is no longer the
// game's. After the game's controls have run, the craft is given its roll rate directly
// (controlsDone), by MouseFlight's own roll rule - into the turn by how far the point flown to
// lies to the craft's side, back level as the nose closes on it (gameFrame, at "The bank"). The
// roll back level with Z is gone with it, and the turn goes on while the craft levels. A / D, the
// roll back upright and a steep dive's roll are the game's Z roll as before.
// R2_MOUSEFLIGHT_NO_BANK=1 leaves the bank to the game.
//
// Engaging: the first mouse movement or flight key in a flight; until then the game flies and
// films as usual (its battle-start camera included). The rig's camera blends in from the game's
// over kBlendIn and back out over kBlendOut when a controller's stick (past a quarter of its
// travel) takes the craft back. A craft that jumps (a respawn) or a new craft starts over.
//
// Camera (setting "Camera follows the aim", on): CameraSetup (hle_CameraSetup) is given the game's
// chase camera; its matrix is replaced for that call (and put back after: the game's own camera
// keeps running) with the rig's, blended with the game's: the craft's position, a steady distance
// behind and height, looking along the rig. The fighter so keeps its place on the screen, as
// MouseFlight's does (its camera is fixed to its rig). The game's own camera swings as the craft
// turns and rolls (in its own axes it sat 0.8 to 4.7 above a craft it sits 4 above at rest, and
// its distance jumped with every uneven step of the craft); followed over 0.3 s, as versions up
// to 17 did, that moved the fighter up and down the screen by 7 degrees at up to 14 degrees a
// second, most of all with the keys. Now the rig keeps the fighter at one angle below the middle
// of the screen: the craft's own, where the game's camera rests behind it against its nose (found
// as described at kRigRatioUnknown: 9.5 degrees for the first mission's craft, 7.9 for the
// snowspeeder). Only the distance changes, slowly (kBackSmooth), with the game camera's: it comes
// closer with the brake (22) and drops back with the boost (72), so the fighter grows and shrinks
// in place. With the snowspeeder's tow cable on a walker the game's camera drops far back (90);
// the rig goes out with it for as long as that lasts (at kTowCameraMode). With an enemy on the
// player's tail the game's camera drops back behind that enemy, to show it (50 to 260 behind the
// craft); the rig goes out there too, a little further and lower than at its own angle (at
// kTailCameraMode).
// A craft with bombs (the Y-wing) has a bombing view in the game: the camera rises and looks down
// at the ground ahead, where the bombs' crosshair is. The rig does the same while the game's own
// camera is there, by less (kBombTiltDeg: 16 degrees below the aim, which leaves the horizon on the
// screen), and from the moment the game's reticle goes. The mouse steers as before; the aim's
// ring is not there to see (the game draws no reticle in that view).
// The cockpit view (no distance behind) keeps the game's camera; there the aim stays within
// kCockpitCone of the nose (in view).
//
// Keyboard (setting "War Thunder keys", on): in flight these keys leave the game's own bindings
// (an input layer above them takes their presses; releases always pass, so a key held when flight
// begins lets go in the game too). As in War Thunder they add to the mouse and never move the aim
// or the camera: W / S move the nose toward the craft's bottom / top as it shows (rolled 90
// degrees, pulling back turns it sideways in the world, as a plane would), Q / E turn it left /
// right; the autopilot keeps pulling to the aim, so a held key shifts the nose off it by a fixed
// amount and letting go brings it back. A / D roll (the game's Z + stick, the roll's rate led up
// and down, a turn under way led out first; W / S with them are the game's own up / down, which
// it takes craft-relative while rolling); let go upside down, the craft is rolled back upright.
// Shift / Ctrl = a throttle, as in War Thunder: held, they move it up / down (kThrottleSecs), and
// it stays where it is left. It is the game's two analog triggers (0x7FC31D30): at its bottom
// the L trigger pulled as far as it goes without its click (the craft's slowest), in the middle
// neither trigger (the game's own speed; a mission starts there), at its top ("100%") the R
// trigger likewise (the craft's top speed as the craft is). Shift held on at the top for
// kWepDwell goes past it ("WEP"): R's click goes out. The click counts on its press (R is one of
// the buttons the game's input object reports only when newly pressed, [input + 0x194]; the
// craft's +0x17C handler takes it through its +0x19C, 0x7FC35A58): it closes the wings of the
// X-wing, the B-wing and PLAYERcraftRudi (top speed x 1.5, no firing: e.g. the X-wing's
// 0x7FC64A84 and 0x7FC64D38) and opens them if they are closed, so it goes out only while they
// are the other way (wingFlagOffset); on the A-wing, the T-16 and the snowspeeder it starts
// their burst of speed (ready 15 s after the last one), so there it goes out again every
// kWepRepeat. WEP stays on with the keys let go, until Ctrl is pressed or the wings are opened
// in the game's own way, by a press of fire (A / B).
// Ctrl is also the brake itself: while it is held the game gets the L trigger pulled through its
// click, at once and whatever the throttle (the full brake, as before there was a throttle: one
// that only came down at the throttle's pace could not make an enemy behind overshoot), and the
// throttle comes down under it at its own pace; let go, the craft flies at the throttle again.
// L's click held opens closed wings in the game (the craft's +0x17C handler, once they have
// stopped moving), so R's click is not sent with it; if Ctrl is let go before the wings have
// opened, R's click opens them.
// The Imperial shuttle's wings are another matter (its +0x17C handler, 0x7FC58DB8, and its
// +0x18C, 0x7FC590E8): it starts with them down (its flight: top speed x 1.8, handling x 0.8),
// L's click held folds them up once they are still (top speed x 1, full handling) and they stay
// up until R's click is pressed with them still, which lets them down again. With Ctrl sending
// L's click on every press and R's click going out only past the top, they were up from the
// first touch of the brake until WEP. Now they are up only with the brake: while Ctrl is held
// (the game folds them) and with the throttle at its bottom (L's click goes out there too, for
// this craft); otherwise, when they are up and still, R's click goes out to let them down.
// R's click is the button alone: the R trigger's value stays what the throttle makes it.
// throttleBar gives the menu's overlay (gfx/menu.cpp) the bar it draws beside the game's shield
// display. C = free look.
//
// Buttons in flight (with the pointer locked): left = A (fire), right = B, middle = Y (targeting
// computer).
//
// Reticle: ReticleDraw (0x7FC6BFA8) draws four sprites through HudSpriteDraw (0x7FC69634) from the
// texture objects at reticle +0x0C (hud_cross_l: the outer ring), +0x38 (hud_cross_s: the small
// ring), +0x64 / +0x90 (hud_cross_ll / _rl: the side lines). The outer ring sits at the craft's
// position + 70 units along its nose, the small ring at 320 units, both projected with the view
// at [r13-0x5020] = [0x80095D80] (view matrix +0x74, 3x4; projection +0xA4, 4x4; x / w, y / w in
// the reticle's -1..1 screen units); the side lines either side of the outer ring's nose point.
// While mouse flight is engaged the outer ring goes to the aim's point 70 units out, projected
// the same way and kept inside the screen; the small ring and side lines stay on the nose.
#include "mouse_flight.h"

#include <SDL3/SDL_scancode.h>
#include <dolphin/pad.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "settings.h"

namespace rt::mouseflight {
namespace {

constexpr float kPi = 3.14159265f, kDeg = kPi / 180.f;
constexpr float kAimDegPerPx = 0.06f;  // at 100% speed
constexpr float kCockpitCone = 35.f * kDeg;  // the aim within the cockpit's view
constexpr float kOverride = 0.25f;  // a controller's stick past this fraction of its travel takes over
constexpr float kRingDistance = 70.f;  // ReticleDraw's outer ring distance (r2-0x6734)
constexpr float kCamSmooth = 5.f;      // MouseFlight's camSmoothSpeed
constexpr float kLookSmooth = 20.f;    // ... and the free look's own (C held): the camera catches up with the look 4 times as fast (at the aim's pace it felt sluggish)
constexpr float kCamMinBack = 3.f;     // a game camera closer behind the craft is the cockpit's
constexpr float kCamMaxDistance = 400.f;
constexpr float kBlendIn = 0.8f, kBlendOut = 0.5f;  // s: the rig's camera blending in / out
constexpr float kAimSmooth = 0.03f;    // s: the aim the autopilot follows, low-passed (the mouse's steps)
// How fast the craft answers. Versions 12 and 13 slowed this down against pops that were not the
// turn's at all (the craft's place was being moved, see eyeOffsetUpdate): kTau went from 0.15 to
// 0.20, kInertia came in at 0.08 and the keys were eased over 0.12 s. A flick of the mouse then
// took 0.2 - 0.3 s to turn the craft at its full rate (the game's own stick: two frames). Since
// version 22 they are back near what the game does.
constexpr float kTau = 0.15f;          // s: the nose closes on the aim this fast at 100% response
constexpr float kInertia = 0.03f;      // s: the turn rate follows what the autopilot wants this fast (two frames: no rate changes whole in one)
constexpr float kKeyEase = 0.05f;      // s: W / S, Q / E come in and go out over this
// [steer-consts-begin]
constexpr float kKeyPitchRate = 50.f;    // deg/s: W / S turn the nose this fast toward the craft's bottom / top as it shows, for as long as they are held
constexpr float kKeyNear = 30.f * kDeg, kKeyFar = 60.f * kDeg;  // ... the nose still kept on the aim to the craft's sides while the aim is this near (in full .. not at all)
constexpr float kKeyYawOff = 13.f;       // deg: Q / E toward its left / right
constexpr float kAimMaxElev = 85.f * kDeg;  // the aim's elevation as its heading and elevation are taken (and how far down the bombing view tilts)
constexpr float kPolarFrom = 50.f * kDeg, kPolarFull = 70.f * kDeg;  // the nose or the aim this far up or down: the aim is taken along the shortest way, from the first in part, from the second alone
constexpr float kRollBase = 58.8f;       // deg/s: the game's roll (Z) for the whole stick as Z goes down; 3 x that after half a second
constexpr float kRollAccel = 800.f, kRollDecel = 1200.f;  // deg/s^2: the roll's rate is led up / down this fast
constexpr float kRollStop = 3.f;         // deg/s: below this the roll is over and Z is let go
constexpr float kRollMinOn = 0.08f;      // s: a tap of A / D holds Z at least this long
constexpr float kUpright = 60.f * kDeg;  // left upside down, the craft is rolled back to this bank
constexpr float kRightMax = 2.5f;        // s: a roll back upright given up after this (the game does not roll)
constexpr float kRightIn = 30.f;         // deg/s: with more than this asked along the craft's own up / down no roll back upright begins
constexpr float kDiveReach = 0.3f, kDiveReachOut = 0.45f;  // a steep dive: the turn moves the nose by less than this per degree turned (nose down past 73 degrees), until by more than this (63)
constexpr float kDiveIn = 6.f, kDiveOut = 2.f;             // deg/s: there the craft is rolled toward the way asked with more than this asked across its top, until less than this is
constexpr float kDiveRoll = 5.f;                           // 1/s: that roll's rate per second of the angle to go
constexpr float kLeadInRate = 12.f, kLeadInDecel = 700.f, kLeadInMax = 0.12f;  // deg/s, deg/s^2, s: the turn led out before a roll
constexpr float kModeHold = 0.15f;       // s: the turn's axis (the stick's up / down past half or not) changes no faster
constexpr float kUnitHold = 0.8f;        // units: the stick sent moves to a neighbouring unit only past this
constexpr float kLevelFrom = 3.f * kDeg, kLevelDone = 0.6f * kDeg;  // the roll back level: from this bank, to this
constexpr float kLevelBusy = 8.f * kDeg;                            // banked past this it begins while a little is still asked:
constexpr float kLevelInLat = 3.f, kLevelIn = 12.f;                 // deg/s: less than this across the craft's top, and less than this in all;
constexpr float kLevelOutLat = 6.f, kLevelOut = 20.f;               //   it stops with more than this asked
constexpr float kLevelEase = 2.5f, kLevelMax = 60.f;                // 1/s, deg/s: its rate is this much of the bank per second, no more than this,
constexpr float kLevelMin = 8.f, kLevelAccel = 300.f;               // deg/s, deg/s^2: no less than this (so it ends); it comes up to its rate this fast
// The bank given to the craft directly (this branch; at "The bank" below), by MouseFlight's rule:
constexpr float kBankSens = 5.f;           // MouseFlight's sensitivity: the roll into the turn is whole with the point flown to 1/5 to the craft's side (11.5 degrees)
constexpr float kBankFull = 10.f;          // deg: MouseFlight's aggressiveTurnAngle: the point flown to this far off the nose, the roll is all into the turn; nearer, part of it is back level
constexpr float kBankMax = 70.f * kDeg;    // the bank into a turn goes no further (MouseFlight's goes to 90 and over: past 90 the game takes the craft as upside down and turns it the other way round),
constexpr float kPitchInside = 1.f;        // deg: the nose is flown no closer than this to a pitch limit of the craft's own (the snowspeeder's: 35 degrees)
constexpr float kBankInside = 3.f;         // deg: ... and stays this far inside the craft's own bank limits (the game's: 60 degrees in the flights so far, so 57)
constexpr float kBankRate = 120.f;         // deg/s: the roll's rate for the whole of MouseFlight's roll input
constexpr float kBankAccel = 500.f, kBankDecel = 1200.f;  // deg/s^2: that rate comes up / goes down no faster
constexpr float kBankFlat = 0.6f, kBankSteep = 0.85f;     // sin^2 of the nose's elevation: the bank is flown in full below the first (51 degrees), not at all past the second (67)
constexpr float kBankDriftSmooth = 0.1f, kBankDriftMax = 60.f;  // s, deg/s: the bank's own drift beside the rate given is taken over this long, and no larger than this
// [steer-consts-end]
constexpr int kMinUnits = 5;             // the smallest stick that surely moves the nose (the game ignores 1 - 3 or 4 units)
constexpr float kMinTurn = 2.16f, kMinPitch = 1.74f;  // deg/s at kMinUnits
constexpr float kRestSettle = 0.75f, kRestWake = 2.5f;  // deg/s asked: banked, the stick rests below the first until past the second
constexpr u32 kCameraManagerPtr = 0x80095DC8;  // [r13 - 0x4FD8]: its +0x384 is the camera's matrix as the HUD takes it (0x7FC1CE38)
// the rig's distance behind the craft and height above it:
constexpr float kBackSmooth = 1.2f;    // s: the distance follows the game camera's this slowly (closer with the brake, back with the boost)
constexpr float kBackQuick = 0.25f;    // s: ... and this quickly until it is known for the craft:
constexpr float kBackKnown = 1.f;      // s: once the game's camera has been where it belongs behind the craft for this long in all
// The height over the distance is each craft's own: where the game's camera rests behind it, taken
// against the craft's nose. The game's camera at rest sits a fixed height above and distance
// behind the craft in its own axes and looks a little below the craft's nose (seen so far: 4.05
// over 30.0 and 1.8 degrees for the first mission's craft, 1.78 over 29.8 and 4.5 degrees for the
// snowspeeder; 3.47 over 45.9 and 3.48 over 43.6 for two others). The rig looks along the aim,
// where the nose is when the craft flies on, so its angle is those two together: the fighter then
// sits as far below the aim's ring as it sits below the game's own reticle (9.5 degrees for the
// first, 7.9 for the snowspeeder). It is taken from the game's camera when that is at rest:
constexpr float kRigRatioUnknown = 0.14f;  // until then
constexpr float kAngleCalm = 5.f;          // deg/s: the craft turns and rolls slower than this (low-passed over kAngleRateSmooth:
constexpr float kAngleRateSmooth = 0.25f;  //   frame by frame the stick's smallest steps alone broke it, and no angle was found in a 5 minute flight)
constexpr float kAngleCalmSecs = 0.4f;     // for this long,
constexpr float kAngleSettledSecs = 0.3f;  // the game camera's distance and height have stood still for this long (within 1.8 units/s and 0.03 /s),
constexpr float kAngleQuietSecs = 2.5f;    // no brake or boost for this long (they move the game's camera closer and further),
constexpr float kAngleAlong = 0.97f;       // the game's camera looks along the craft's nose (the cosine: within 14 degrees), not across it,
constexpr float kAngleTakeSecs = 0.5f;     // and all that for this long: then the mean of it is the craft's angle
constexpr float kAngleRefine = 2.f;        // s: later such moments still move it, this slowly
constexpr float kAngleSmooth = 0.6f;       // s: the rig goes to the angle this fast
constexpr float kBackMax = 80.f;           // the rig's distance follows the game camera's no further than this
// The game's own bombing view (a craft with bombs, the Y-wing: the camera rises and looks down at
// the ground ahead, where the bombs' crosshair is; the reticle is not drawn). Seen in its own
// axes: 39 behind the craft, the craft 1.1 above its line, looking 33 degrees below the craft's
// nose (25 - 40 while the craft pitches); it is there 0.5 s after it starts.
// The rig looks below the aim from as far behind as the game's camera, the craft just above its
// line - by kBombTiltDeg, not the game's 33 degrees: with 33 neither the horizon nor the place the
// craft flies to is on the screen (20 degrees from its middle to its top); with 16 both the
// horizon and the ground 33 degrees down are. (R2_MOUSEFLIGHT_BOMB_TILT=<degrees> tries another.)
constexpr float kBombTiltDeg = 16.f;
constexpr float kBombRaw = -0.029f;        // the craft's height over the distance there (above the camera's line)
constexpr float kBombBlend = 0.375f;       // s: the rig goes there and back this fast (0.25 until version 26: too fast)
// When the rig goes (read from the game's code; versions 25 and 26 watched the game camera's pose
// and the reticle instead, and went 0.2 - 0.8 s after the button):
// - The game's bombs (BombWeaponUpdate 0x7FC3A7A0, weapon slots 1 - 3) take the secondary button
//   through WeaponTrigger (0x7FC397D4), which answers when the button is let go, not when it is
//   pressed (a held button charges another weapon on a craft that has one, weapon +0x51C). With
//   the view off (weapon +0x14 = 0) and bombs left, letting go turns it on: +0x14 = 1, and outside
//   the cockpit the camera manager is given camera mode 13 (0x7FC1AD24: a camera description with
//   +0x378 = 13, taken over 0.5 s by 0x7FC19374). With the view on, letting go drops a bomb.
// - The camera manager's current description is at +0x704, so its mode is manager +0xA7C (1 is
//   the cockpit) while byte +0xE04 is set. It is 13 from the frame the button is let go until the
//   view ends (0x7FC1AE20: the Y-wing firing its lasers, the last bomb gone, a held button
//   starting to charge), again at once.
// So the rig is in its bombing view while the game's camera mode is 13: from the frame the button
// is let go. (Version 27 went when the button was pressed. Wrong: the button held is the ion
// cannon, which fires forward, so only letting it go says which of the two it is.)
// The Falcon's gun (GunAim, below)
constexpr float kGunEase = 0.2f;           // s: the gun's aim follows the mouse's this slowly (without it the gun jerked with every move of the mouse; 0.25 in version 45),
constexpr float kGunFollow = 0.8f;         // ... and the gun turns this much of the way to that aim each frame
constexpr float kGunFine = 0.21f;          // deg: the game leaves the gun where it is while the aim asked for is nearer than 0.2: a smaller move is asked for as one of this size, turned only as far as meant,
constexpr float kGunLeast = 0.035f;        // deg: ... down to this (the game's slowest turn, 2 deg/s, for a frame)
constexpr u32 kTowCameraMode = 12;         // the game's camera mode with the snowspeeder's tow cable on a walker
constexpr float kTowBlend = 0.5f;          // s: the rig goes out to the tow cable view's distance and back this fast,
constexpr float kTowSmooth = 0.35f;        // s: ... follows the game camera's distance there this slowly outward
constexpr float kTowSmoothIn = 3.f;        // s: ... and this slowly inward (the game's camera swings between 79 and 95 as the speeder circles: the rig stays out),
constexpr float kTowBackMax = 100.f;       // ... and no further than this
constexpr u32 kTailCameraMode = 11;        // the game's camera mode with an enemy on the player's tail
constexpr float kTailBehind = 25.f;        // the rig stands this much further back there than the game's camera (which is 20 behind the enemy),
constexpr float kTailUp = 10.f;            // ... and this far above the craft's line, as the game's is
constexpr float kTailBlend = 0.5f;         // s: the rig goes out there this fast (the game's camera is 90% of the way out after 0.85 s),
constexpr float kTailBlendOut = 0.8f;      // s: ... and comes back this fast (the game's: 0.9 s)
constexpr float kTailSmooth = 0.15f;       // s: ... following the game camera's distance this slowly
constexpr float kTailBackMax = 300.f;      // ... no further than this (the game's went to 264 in a flight)
constexpr float kTailAfter = 1.f;          // s: the game's camera is still on its way back in for this long after that view (0.9 s in a flight)
constexpr u32 kBombCameraMode = 13;
constexpr float kBombOut = 0.176f;         // (the game's camera looking more than 10 degrees below the nose is not at rest)
constexpr float kMouseStep = 0.05f;    // rad: the mouse turns the aim in steps no larger
constexpr float kLookSpeed = 2.f;      // the free look (C) turns this many times as far as the aim for the same move of the mouse (1 until version 41: too slow to look round)
constexpr int kStickDead = 15, kStickMax = 72;
// The throttle (Shift / Ctrl). A trigger's value: the game's pad code (0x7FC23FA4, after PADClamp) reads (value - 30) / 140, full at 170
constexpr float kTriggerRest = 30.f, kTriggerTravel = 140.f;
constexpr float kThrottleSecs = 1.f / 1.5f;  // s: a key held moves the throttle from the game's own speed to its top or its bottom in this time (1 s until version 38: too slow)
constexpr float kWepDwell = 0.35f;     // s: Shift held on at the top for this long goes past it (R's click)
constexpr float kWepRepeat = 1.f;      // s: on a craft without wings R's click goes out again this often while past the top (the burst of speed starts when it is ready)
constexpr float kClickHold = 0.12f;    // s: R's click is held this long (several game frames: the game takes its press),
constexpr float kClickGap = 0.2f;      // s: ... and let go at least this long
constexpr int kClickTries = 3;         // on a craft with wings: R's click goes out no more often than this for the wings to close or open
constexpr u32 kShuttleClass = 0x7FDC3708;  // PLAYERcraftShuttle (its vtable)
constexpr u32 kShuttleWings = 0xAE8;       // ... its wings' byte (0x7FC58D8C / 0x7FC58D60 read it), the float after it their timer
constexpr u32 kViewPtr = 0x80095D80;  // [r13-0x5020]: the view the game projects the reticle with
constexpr u32 kEngineCameraPtr = 0x80096200;  // [r13-0x4BA0]: the camera the models are drawn for (its position +0x3C, 0x7FD33C50)
constexpr u32 kNoEyeOffset = 0x7FDE81CE;      // (byte) the game leaves the crafts' places from the eye alone

struct V3 {
    float x, y, z;
};
constexpr V3 kUp{0.f, 1.f, 0.f};

std::atomic<int> s_phase{0};
std::mutex s_mu;  // the event pump, the game's frames and the retrace polls
// (s_mu) from the pointer layer
float s_pendingX = 0.f, s_pendingY = 0.f;
bool s_moved = false;
bool s_left = false, s_right = false, s_middle = false;
// (s_mu) the War Thunder keys held, from the key layer
struct Keys {
    bool w = false, a = false, s = false, d = false, q = false, e = false, boost = false, brake = false, look = false;
};
Keys s_keys;
bool s_keyEngage = false;  // a flight key was pressed (engages like the mouse)
// (s_mu) from the game's frames for the polls and the layers
bool s_keysOn = false;     // the keys fly: in flight with the setting on
bool s_camOn = false;      // the rig may take the camera
bool s_flying = false;     // the player's craft flies and mouse flight is on
bool s_engaged = false;    // the autopilot steers
int s_unitsX = 0, s_unitsY = 0;  // the stick for the polls, in units after the dead zone (+x right, +y nose down)
float s_roll = 0.f;        // not 0: Z goes out with the stick (the game's roll: A / D, or back upright)
bool s_disengage = false;  // (from apply) a controller's stick took over

// game-frame state (the game's fiber only)
u32 s_craft = 0;
bool s_have = false;
V3 s_prevF{0.f, 0.f, 1.f}, s_prevPos{0.f, 0.f, 0.f};
float s_turnSide = 1.f;        // the side of the last turn (kept when the aim is straight behind)
bool s_zPhys = false;          // (s_mu, from apply) a controller's Z is held (the game's roll)
float s_rateE = 0.f, s_rateR = 0.f;      // deg/s: the nose's motion asked for, up and to the right (after the inertia)
float s_keyPitch = 0.f, s_keyYaw = 0.f;  // W / S and Q / E as axes (-1..1), eased
float s_accX = 0.f, s_accY = 0.f;        // deg: turn owed below the stick's smallest step
float s_prevShown = 0.f, s_prevLy = 0.f; // last frame's roll and the left axis's height (for two frames ahead)
bool s_prevInit = false;
// [steer-state-begin]
bool s_zOn = false;                      // Z is held for a roll (A / D, or back upright)
float s_zHold = 0.f;                     // s: for how long (the game's roll rate grows with it)
float s_rollRate = 0.f;                  // deg/s: the roll's rate being flown (+: to the right)
float s_rollHeld = 0.f;                  // A / D as it counts (-1 / +1; kept through a tap's lead-in)
float s_zPull = 0.f;                     // deg/s: the pull sent with the roll
float s_leadIn = 0.f;                    // s: a roll is asked for, the turn is being led out
float s_rightDir = 0.f;                  // the roll back upright: -1 / +1, 0 none
float s_rightSecs = 0.f, s_rightWait = 0.f;  // s: how long it has taken; none for this long (it was given up)
bool s_bigY = false;                     // the stick's up / down is past half as sent (the game's turn axis with a steep nose)
float s_modeSecs = 0.f;                  // s since that changed
bool s_freeBank = false;                 // the stick's up / down is past half as the game takes it (its banking runs free)
bool s_prevZ = false;                    // the last frame's stick went out with Z
float s_prevE = 0.f, s_prevH = 0.f;      // the nose's elevation and heading the last frame
bool s_zCan = true;                      // the game rolls the craft with Z now (it does not in a mission's first seconds)
bool s_zWorks = true;                    // ... and the roll back level or upright is flown with it
V3 s_rateV{0.f, 0.f, 0.f};               // the nose's motion asked for as a vector in the world (s_rateE and s_rateR are its parts)
V3 s_steerU{0.f, 1.f, 0.f};              // the craft's up the last frame
bool s_diveOn = false;                   // a steep dive: the craft is being rolled toward the way the nose is asked to go
bool s_diveTop = true;                   // ... its top (not its bottom)
bool s_bankWorks = false;                // the craft's roll rate is given to it directly (after the game's controls, controlsDone)
bool s_bankSet = false;                  // ... this frame
float s_bankRate = 0.f;                  // deg/s: the bank's rate asked for (+: to the right)
float s_bankGive = 0.f;                  // deg/s: the roll rate to give the craft for it
float s_bankGiven = 0.f;                 // deg/s: the rate the craft was given the last frame (controlsDone) ...
bool s_bankGave = false;                 // ... if it was
float s_bankDrift = 0.f;                 // deg/s: how fast the bank changes by itself beside the rate given
float s_bankWant = 0.f;                  // (for the log) the bank the turn asks for
float s_bankLo = -60.f, s_bankHi = 60.f; // deg: the craft's own bank limits (its settings +0x48 / +0x4C)
float s_pitchLo = -360.f, s_pitchHi = 360.f;  // deg: the craft's own pitch limits (its settings +0x38 / +0x3C; the fighters': -360 / 360, none)
int s_zTail = 0;                         // frames: the game still answers sticks that were sent with Z
// [steer-state-end]
bool s_resting = false;                  // banked with little asked of the nose: the craft is rolled back level until more is asked
int s_bankAge = 1000;                    // frames since the game's controls last ran for the craft (controlsDone)
float s_bankGame = 0.f;                  // (for the log) the roll rate the game's controls worked out themselves the last time
bool s_bankZ = false;                    // (for the log) ... and the game saw Z held then: the roll rate was left to it
float s_turnSent[2] = {0.f, 0.f};        // deg/s: the turn asked the last frame and the one before (still on its way)
V3 s_aim{0.f, 0.f, 1.f}, s_aimF{0.f, 0.f, 1.f};  // the mouse aim, and the one the autopilot follows
bool s_look = false;  // C: free look
V3 s_lookDir{0.f, 0.f, 1.f};
float s_rightSign = 1.f, s_upSign = 1.f;  // the rig's right / up as they show on the screen
double s_flightSecs = 0.0, s_lastLog = -1.0;
// the camera rig (MouseFlight's cameraRig): where it looks, its up; the game camera's last forward
V3 s_camF{0.f, 0.f, 1.f}, s_camUp = kUp, s_gameCamF{0.f, 0.f, 1.f}, s_gameCamU = kUp;
bool s_camInit = false, s_haveGameCam = false;
float s_blend = 0.f;       // 0: the game's camera .. 1: the rig's (linear; eased where applied)
bool s_cockpit = false;    // the game's camera has no distance behind the craft
bool s_camActive = false;  // the last CameraSetup in flight was given the rig's camera
V3 s_viewL{1.f, 0.f, 0.f}, s_viewU{0.f, 1.f, 0.f}, s_viewF{0.f, 0.f, 1.f}, s_viewPos{0.f, 0.f, 0.f};  // that camera
float s_rawBack = 0.f, s_rawUp = 0.f, s_rawSide = 0.f;  // the game camera's distance behind the craft, height and place to the side, in its own axes
float s_backF = 0.f, s_upF = 0.f;      // the rig's: its distance (the game's, slowly) and height (the distance x s_ratio)
float s_ratio = kRigRatioUnknown;      // the rig's height over its distance
bool s_offsetInit = false;
// each craft's own angle (see kRigRatioUnknown), by the craft's settings and class, kept for the session
struct CraftAngle {
    u32 settings = 0, cls = 0;
    float ratio = 0.f, speed = 0.f;
};
CraftAngle s_angles[16];
int s_angleNext = 0;
u32 s_angleSettings = 0, s_angleClass = 0;  // the craft flown
bool s_angleHave = false;
float s_angle = 0.f;                        // its angle, once found
float s_angleSum = 0.f, s_angleSecs = 0.f;  // the game's camera at rest so far (for the first mean)
float s_calmSecs = 0.f, s_settledSecs = 0.f, s_quietSecs = 0.f, s_prevRawBack = 0.f, s_prevRaw = 0.f, s_handlingMax = 0.f;
float s_turnRate = 99.f;                    // deg/s: the craft's turning and rolling, low-passed
float s_belowDeg = 0.f;                     // (for the log) how far below the craft's nose the game's camera looks
float s_angleSpeed = 0.f;                   // the craft's speed where its angle was taken (the slowest without the brake counts)
bool s_padBrake = false, s_padBoost = false;  // (s_mu) the brake / boost as the game's pad has them, whoever pressed (since the last game frame)
// (s_mu) the throttle (Shift / Ctrl: apply)
float s_throttle = 0.f;                     // -1: slowest (the L trigger), 0: the game's own speed (neither trigger), 1: top speed (the R trigger)
bool s_wep = false;                         // past the top: R's click has gone out (the wings closed, the burst of speed)
float s_wepDwell = 0.f;                     // s: Shift held at the top so far
bool s_wepSeenShut = false;                 // (a craft with wings) ... and the wings have been seen closed since
bool s_wepWait = false;                     // it ended by itself (the wings were opened): not again until Shift is let go
bool s_wingsOpenWanted = false;             // (a craft with wings) Ctrl took the throttle back from there: R's click goes out until the wings are open
int s_clickTries = 0;                       // R's click has gone out this many times for the wings to close or open
float s_clickHold = 0.f, s_clickGap = 0.f;  // s: R's click stays held this much longer / waits this much longer before it can go out again
float s_wepRepeat = 0.f;                    // s: (a craft without wings) until R's click goes out again
std::chrono::steady_clock::time_point s_pollAt;  // the last poll
bool s_pollInit = false;
u32 s_throttleCraft = 0;                    // (from the game's frames) the craft the throttle was last set for
bool s_hasWings = false;                    // (from the game's frames) the craft has wings that R's click closes and opens,
bool s_wingsShut = false;                   // ... and they are closed or closing
bool s_shuttle = false;                     // (from the game's frames) the craft is the Imperial shuttle,
bool s_shuttleUp = false, s_shuttleStill = true;  // ... its wings are folded up or folding / are not moving
float s_bomb = 0.f;                         // the rig's share of the bombing view (0 - 1)
bool s_bombOn = false;
int s_gunAge = 1000;                        // frames since the Falcon gun's update last ran (GunAim)
bool s_gunOn = false;                       // the mouse aims the gun
bool s_gunInit = false;                     // ... from where the gun was
float s_gunPitch = 0.f, s_gunYaw = 0.f;     // deg: where the mouse has the gun aim, in the game's own angles (+: down, +: to the left)
float s_gunMovePitch = 0.f, s_gunMoveYaw = 0.f;  // deg: the mouse's moves not yet taken into that
float s_gunEasePitch = 0.f, s_gunEaseYaw = 0.f;  // deg: the aim the gun is turned to: the mouse's, eased (kGunEase)
float s_gunCurPitch = 0.f, s_gunCurYaw = 0.f;    // deg: where the gun is
float s_gunDt = 1.f / 60.f;                 // s: the game's step
float s_gunSeenYaw = 0.f, s_gunSeenPitch = 0.f;  // (which way the gun's angles turn the view: sums of angle x the view's turn)
float s_gunSignYaw = -1.f, s_gunSignPitch = -1.f; // the gun's angle for a look to the right / up (the pitch began as + 1 until version 43: wrong, see gameFrame)
u32 s_gunLogged = 0;                        // (for the log) the gun's numbers were written for this object
bool s_gunRefused = false;                  // (for the log) ... and were not what the game's code makes of them
float s_tow = 0.f;                          // the rig's share of the tow cable view (0 - 1)
float s_towBack = 0.f;                      // the rig's distance in it
bool s_towOn = false;
float s_tail = 0.f;                         // the rig's share of the view with an enemy on the tail (0 - 1)
float s_tailBack = 0.f;                     // the rig's distance in it
bool s_tailOn = false;
float s_tailAgo = 99.f;                     // s since the game's camera was last in that view
float s_backSecs = 0.f;                     // s: the game's camera has been where it belongs behind this craft for this long since the rig's distance was begun
u32 s_camMode = 0;                          // (for the log) the game's camera mode
int s_reticleAge = 1000;                    // game frames since the game last drew its reticle

// R2_MOUSEFLIGHT_STEPTEST=1: a measurement of the game's own response to the stick. From 3 s into
// the first flight it sends a fixed sequence of stick steps itself (the player keeps off the mouse
// and keyboard for about 50 s) and logs the craft's whole matrix every frame: left / right steps of
// 8-72 stick units (after the SDK's 15-unit dead zone), up / down steps, a diagonal, then a roll
// (Z with the stick) and a pause (does the game roll back by itself?), and steps again rolled.
struct TestStep {
    float secs;
    int x, y;  // stick units after the dead zone (+x right, +y up = nose down)
    bool z;
};
const std::vector<TestStep> kStepTest = [] {
    std::vector<TestStep> v;
    const auto add = [&](int x, int y, float hold, bool z = false) {
        v.push_back({hold, x, y, z});
        v.push_back({1.0f, 0, 0, false});
    };
    for (int u : {8, 16, 24, 32, 44, 58, 72}) add(u, 0, 1.2f);
    add(-24, 0, 1.2f), add(-72, 0, 1.2f);
    for (int u : {8, 16, 32, 58, 72}) add(0, -u, 1.2f);  // pulled back: nose up
    add(0, 32, 1.2f);                                     // pushed: nose down
    add(44, -44, 1.2f);                                   // diagonal
    v.push_back({0.25f, 72, 0, true});  // a roll (Z + right)
    v.push_back({3.0f, 0, 0, false});   // let go: does the game roll back?
    add(44, 0, 1.2f), add(0, -44, 1.2f), add(-44, 0, 1.2f);
    v.push_back({0.25f, -72, 0, true});  // roll back
    v.push_back({2.0f, 0, 0, false});
    return v;
}();
const bool s_stepTestOn = envFlag("R2_MOUSEFLIGHT_STEPTEST");
// R2_MOUSEFLIGHT_NO_ZLEVEL=1 (a comparison): the craft is not rolled back level or upright with Z;
// the stick rests instead and the game rolls it by itself, as up to version 18
const bool s_zLevelOff = envFlag("R2_MOUSEFLIGHT_NO_ZLEVEL");
// R2_MOUSEFLIGHT_NO_BANK: the craft's bank is left to the game (as on the branch this one is made
// from), to compare. R2_MOUSEFLIGHT_BANK_GAIN=<number>: how readily the craft banks (the point
// flown to counts as that many times as far off the nose; 1 is MouseFlight's own).
const bool s_bankOff = envFlag("R2_MOUSEFLIGHT_NO_BANK");
// R2_MOUSEFLIGHT_NO_GUN: the Falcon's gun is left to the stick (GunAim)
const bool s_gunOff = envFlag("R2_MOUSEFLIGHT_NO_GUN");
const float s_bankGain = [] {
    const char* v = std::getenv("R2_MOUSEFLIGHT_BANK_GAIN");
    const float g = v ? float(std::atof(v)) : 1.f;
    return g >= 0.25f && g <= 4.f ? g : 1.f;
}();
// R2_MOUSEFLIGHT_THROTTLE_SECS=<seconds>: how slowly Shift / Ctrl move the throttle (kThrottleSecs)
const float s_throttleSecs = [] {
    const char* e = getenv("R2_MOUSEFLIGHT_THROTTLE_SECS");
    return std::clamp(e && *e ? float(atof(e)) : kThrottleSecs, 0.1f, 10.f);
}();
// R2_MOUSEFLIGHT_BOMB_TILT=<degrees>: how far below the aim the rig looks in the bombing view (kBombTiltDeg)
const float s_bombTilt = [] {
    const char* e = getenv("R2_MOUSEFLIGHT_BOMB_TILT");
    return std::clamp(e && *e ? float(atof(e)) : kBombTiltDeg, 0.f, 45.f) * kDeg;
}();
// R2_MOUSEFLIGHT_NO_EYEFIX=1 (a comparison): the craft's place from the view's eye is left to the
// game with the rig's camera too, as up to version 20 (see DrawnCraft)
const bool s_eyeFixOff = envFlag("R2_MOUSEFLIGHT_NO_EYEFIX");
int s_eyeRig = 0;  // game frames left in which the view's eye is (or the crafts' places still are from) the rig's
bool s_stepTestDone = false;
int s_stepIndex = -1;  // (s_mu) the step being sent, -1: none
s8 s_sentX = 0, s_sentY = 0;  // (s_mu) the raw stick the last poll sent
bool s_sentZ = false;

// R2_MOUSEFLIGHT_LOG=2: what each part showed in the last frame, to find a pop (game's fiber)
struct Probe {
    bool cam = false, rig = false, ring = false, moved = false;
    V3 camF{0.f, 0.f, 1.f};
    float back = 0.f, up = 0.f, side = 0.f;      // the camera from the craft, in its own axes
    float ringX = 0.f, ringY = 0.f;              // the outer ring as drawn (-1..1)
    float noseX = 0.f, noseY = 0.f;              // where the game put it (on the nose)
    V3 craftAtCam{0.f, 0.f, 0.f};                // the craft's position when the camera was set
    float rawBack = 0.f, rawUp = 0.f, rawSide = 0.f;  // the game's own camera from the craft, in its own axes
    bool fig = false;
    float figX = 0.f, figY = 0.f;                // the craft's position on the screen at the HUD's draw (-1..1)
    float figMoved = 0.f;                        // how far the craft moved between the camera's setup and the HUD's draw
    bool drawn = false;
    V3 drawnOff{0.f, 0.f, 0.f};                  // where the game's own place from the eye would have drawn the fighter, from its place (the rig camera's left, up, forward)
    float pulled = 0.f;                          // how far the game's own would have moved the craft itself this frame
};
Probe s_probe, s_probePrev;
u64 s_probeTb = 0;

// the reticle (the game's fiber, inside ReticleDraw)
u32 s_reticle = 0;
bool s_ringValid = false, s_ringDrawn = false;
float s_ringX = 0.f, s_ringY = 0.f;
bool s_noseHidden = false;  // the nose's markers' points are behind the camera or far out of view

const bool s_log = envFlag("R2_MOUSEFLIGHT_LOG");
const bool s_logFrames = [] {  // R2_MOUSEFLIGHT_LOG=2: a line every frame (to see a pop)
    const char* e = getenv("R2_MOUSEFLIGHT_LOG");
    return e && atoi(e) >= 2;
}();

float rf(u32 a) { return float(s2d(rd32(a))); }
void wf(u32 a, float v) {
    u32 b;
    memcpy(&b, &v, 4);
    wr32(a, b);
}
V3 add(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 mul(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
V3 lerp(V3 a, V3 b, float t) { return add(a, mul(sub(b, a), t)); }
float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V3 norm(V3 a, V3 fallback = {0.f, 0.f, 1.f}) {
    const float l = std::sqrt(dot(a, a));
    return l > 1e-6f ? mul(a, 1.f / l) : fallback;
}
V3 rv(u32 a) { return {rf(a), rf(a + 4), rf(a + 8)}; }
float headingDeg(V3 f) { return std::atan2(f.x, f.z) / kDeg; }  // (for the log)
float pitchDeg(V3 f) { return std::asin(std::clamp(f.y, -1.f, 1.f)) / kDeg; }
// a unit vector turned toward another by the fraction t of the angle between them (slerp)
V3 turnToward(V3 a, V3 b, float t) {
    const float d = std::clamp(dot(a, b), -1.f, 1.f);
    const float ang = std::acos(d);
    if (ang < 1e-5f) return b;
    V3 toward = b;
    if (ang > kPi - 1e-3f) toward = norm(cross(a, kUp), {1.f, 0.f, 0.f});  // (opposite: about the vertical)
    const V3 perp = norm(sub(toward, mul(a, dot(a, toward))));
    const float g = ang * t;
    return norm(add(mul(a, std::cos(g)), mul(perp, std::sin(g))));
}
// a unit vector turned by an angle toward a direction (its part across the vector)
V3 nudge(V3 v, V3 dir, float angle) {
    const V3 across = sub(dir, mul(v, dot(v, dir)));
    if (dot(across, across) < 1e-8f) return v;
    const V3 p = norm(across);
    return norm(add(mul(v, std::cos(angle)), mul(p, std::sin(angle))), v);
}
// rows left, up for a forward and an up hint (this game's frame: left = up x forward)
void frameFor(V3 f, V3 upHint, V3& l, V3& u) {
    l = cross(upHint, f);
    if (dot(l, l) < 1e-6f) l = cross(kUp, f);
    if (dot(l, l) < 1e-6f) l = {1.f, 0.f, 0.f};
    l = norm(l);
    u = norm(cross(f, l), kUp);
}

// the craft's matrix (craft +0x84): rows left, up, forward, then the position
struct Frame {
    V3 left, up, fwd, pos;
};
Frame readFrame(u32 m) { return {rv(m), rv(m + 0x0C), rv(m + 0x18), rv(m + 0x24)}; }
Frame readCraft(u32 craft) { return readFrame(craft + 0x84); }

// The fighter as it is shown. The game's craft has no inertia in turning: its turn rates follow
// the stick at once, and the game's own rules switch them in one frame at several lines (the
// banking's rate at half of the stick's up / down and at 60 degrees of bank, the turn's rate when
// the bank crosses level against a turn, its axes at 42 degrees of elevation; one stick unit is
// up to 15% of the full rate). The whole-transform logs of versions 18 and 19 showed what is left
// of the pops to be those: jumps of 10 - 60 deg/s in the craft's turn rates about its own axes,
// from one frame to the next. They cannot be steered away with the stick. So for the scene's draw
// (from the camera's setup to the HUD) the craft's matrix holds an eased attitude: the craft's
// own through two low-passes of kShowSmooth each, as a plane's mass would ease it. A jump of its
// turn rate shows spread over about eight frames; turning steadily the shown craft is a few
// degrees behind (4 at the fastest turn, kShowMax at most, in a fast roll). Its position is the
// craft's own. The matrix is put back before the HUD (the nose's markers stay on the craft's real nose)
// and before the game's next frame, so the game flies the craft as it is. Only with the rig's
// camera (not in the cockpit, where the camera sits in the craft). Version 20 had it on; the pops
// looked the same with and without it (they were the fighter's place, below: DrawnCraft), and it
// set the engine glows off the engines, so it is off unless R2_MOUSEFLIGHT_SMOOTH=1.
constexpr float kShowSmooth = 0.035f;  // s: each of the two low-passes
constexpr float kShowMax = 8.f;        // deg: the shown craft is never farther behind the craft than this
constexpr float kShowSnap = 0.5f;      // cos of 60 degrees: farther behind than this (a respawn), it starts over on the craft
const bool s_showOff = !envFlag("R2_MOUSEFLIGHT_SMOOTH");
bool s_showInit = false;   // the eased attitude follows the craft
bool s_showDone = false;   // worked out for this frame
bool s_showOn = false;     // the craft's matrix holds it right now
u32 s_showCraft = 0;
V3 s_show1[3], s_show2[3];  // the two stages: rows left, up, forward
u32 s_showTrue[9] = {}, s_showWrote[9] = {};
float s_showDt = 1.f / 60.f;  // the game's step for the frame being drawn
float s_showBehind = 0.f;     // deg: the shown craft behind the craft (for the log)
int s_showLost = 0;           // times the game had rewritten the matrix before it was put back
bool s_showPaused = false;    // put back for the reticle's draw

// turns the frame a (three orthonormal rows) toward b by the fraction t of the rotation between them
void turnFrame(V3 (&a)[3], const V3 (&b)[3], float t) {
    const V3 w = mul(add(add(cross(a[0], b[0]), cross(a[1], b[1])), cross(a[2], b[2])), 0.5f);  // the axis x sin(angle)
    const float sn = std::sqrt(dot(w, w)), cs = 0.5f * (dot(a[0], b[0]) + dot(a[1], b[1]) + dot(a[2], b[2]) - 1.f);
    if (sn < 1e-7f) {
        if (cs < 0.f) a[0] = b[0], a[1] = b[1], a[2] = b[2];  // (half a turn apart: no axis)
        return;
    }
    const float ang = std::atan2(sn, cs) * t, c = std::cos(ang), q = std::sin(ang);
    const V3 n = mul(w, 1.f / sn);
    for (V3& v : a) v = add(add(mul(v, c), mul(cross(n, v), q)), mul(n, dot(n, v) * (1.f - c)));
    // (kept orthonormal: forward, then left across it, up from the two with the craft's handedness)
    const float hand = dot(cross(b[2], b[0]), b[1]) >= 0.f ? 1.f : -1.f;
    a[2] = norm(a[2], b[2]);
    a[0] = norm(sub(a[0], mul(a[2], dot(a[0], a[2]))), b[0]);
    a[1] = mul(cross(a[2], a[0]), hand);
}
void showWrite(const V3 (&rows)[3]) {
    for (int r = 0; r < 3; r++) {
        wf(s_showCraft + 0x84 + u32(r) * 12, rows[r].x);
        wf(s_showCraft + 0x84 + u32(r) * 12 + 4, rows[r].y);
        wf(s_showCraft + 0x84 + u32(r) * 12 + 8, rows[r].z);
    }
    for (int i = 0; i < 9; i++) s_showWrote[i] = rd32(s_showCraft + 0x84 + u32(i) * 4);
    s_showOn = true;
}
// the craft's own matrix back (unless the game has written it since)
void showEnd() {
    if (!s_showOn) return;
    s_showOn = false;
    for (int i = 0; i < 9; i++)
        if (rd32(s_showCraft + 0x84 + u32(i) * 4) != s_showWrote[i]) {
            if (s_showLost++ == 0) logf("mouseflight", "shown fighter: the game wrote the craft's matrix during the draw (left as the game has it)");
            return;
        }
    for (int i = 0; i < 9; i++) wr32(s_showCraft + 0x84 + u32(i) * 4, s_showTrue[i]);
}
// for the scene's draw: the eased attitude into the craft's matrix (once a frame; `use`: the rig's camera films it)
void showBegin(u32 craft, bool use) {
    if (s_showOff || s_showOn) return;
    if (!use || !craft) {
        s_showInit = false;
        return;
    }
    const Frame cr = readCraft(craft);
    const V3 t[3] = {norm(cr.left), norm(cr.up), norm(cr.fwd)};
    if (!s_showDone) {
        s_showDone = true;
        const float a = 1.f - std::exp(-s_showDt / kShowSmooth);
        const bool far = s_showInit && (craft != s_showCraft || dot(s_show2[2], t[2]) < kShowSnap || dot(s_show2[1], t[1]) < -0.5f);
        if (!s_showInit || far) {
            for (int i = 0; i < 3; i++) s_show1[i] = s_show2[i] = t[i];
            s_showInit = true;
        } else {
            turnFrame(s_show1, t, a);
            turnFrame(s_show2, s_show1, a);
        }
        // never farther behind than kShowMax (a fast roll held: what belongs to the craft but is
        // placed by the game's own step - shots, perhaps glows - stays on it)
        const auto behind = [&](const V3 (&f)[3]) {
            const float cs = 0.5f * (dot(f[0], t[0]) + dot(f[1], t[1]) + dot(f[2], t[2]) - 1.f);
            return std::acos(std::clamp(cs, -1.f, 1.f)) / kDeg;
        };
        if (const float b1 = behind(s_show1); b1 > kShowMax) turnFrame(s_show1, t, 1.f - kShowMax / b1);
        if (const float b2 = behind(s_show2); b2 > kShowMax) turnFrame(s_show2, t, 1.f - kShowMax / b2);
        s_showBehind = behind(s_show2);
    }
    s_showCraft = craft;
    for (int i = 0; i < 9; i++) s_showTrue[i] = rd32(craft + 0x84 + u32(i) * 4);
    showWrite(s_show2);
    static bool noted = false;
    if (!noted) {
        noted = true;
        logf("mouseflight", "shown fighter: the craft's attitude is eased for the scene's draw (two low-passes of %.0f ms, at most %.0f degrees behind)", kShowSmooth * 1000.f, kShowMax);
    }
}

// a world point to the reticle's -1..1 screen units through the game's view; false behind it
bool project(V3 p, float& sx, float& sy) {
    const u32 view = rd32(kViewPtr);
    if (view < 0x7FC00000u || view >= 0x81800000u) return false;
    float m[12], pr[16];
    for (int i = 0; i < 12; i++) m[i] = rf(view + 0x74 + u32(i) * 4);
    for (int i = 0; i < 16; i++) pr[i] = rf(view + 0xA4 + u32(i) * 4);
    const float v[4] = {m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3], m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7],
                        m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11], 1.f};
    float c[4];
    for (int r = 0; r < 4; r++) c[r] = pr[r * 4] * v[0] + pr[r * 4 + 1] * v[1] + pr[r * 4 + 2] * v[2] + pr[r * 4 + 3] * v[3];
    if (!(c[3] > 1e-4f)) return false;
    sx = c[0] / c[3];
    sy = c[1] / c[3];
    return std::isfinite(sx) && std::isfinite(sy);
}

// a world point to the reticle's screen units, kept inside the screen: off the screen (also
// behind the camera) it goes to the edge on its side, as War Thunder's aim marker does (the
// side from the point's place across the view, not from x / w, which flips behind the camera);
// false only without a view
bool edgePoint(V3 p, float& sx, float& sy) {
    const u32 view = rd32(kViewPtr);
    if (view < 0x7FC00000u || view >= 0x81800000u) return false;
    float m[12], pr[16];
    for (int i = 0; i < 12; i++) m[i] = rf(view + 0x74 + u32(i) * 4);
    for (int i = 0; i < 16; i++) pr[i] = rf(view + 0xA4 + u32(i) * 4);
    const float v[3] = {m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3], m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7],
                        m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]};
    const float w = pr[12] * v[0] + pr[13] * v[1] + pr[14] * v[2] + pr[15];
    float x, y;
    if (w > 1e-4f) {
        x = (pr[0] * v[0] + pr[1] * v[1] + pr[2] * v[2] + pr[3]) / w;
        y = (pr[4] * v[0] + pr[5] * v[1] + pr[6] * v[2] + pr[7]) / w;
    } else {  // behind the camera: its side across the view
        x = pr[0] * v[0] + pr[1] * v[1];
        y = pr[4] * v[0] + pr[5] * v[1];
        if (std::fabs(x) + std::fabs(y) < 1e-6f) x = 0.f, y = -1.f;  // (straight behind: the bottom)
        x *= 1e4f, y *= 1e4f;  // (pushed out to the edge below)
    }
    if (!std::isfinite(x) || !std::isfinite(y)) return false;
    const float k = std::max(std::fabs(x) / 0.94f, std::fabs(y) / 0.9f);
    if (k > 1.f) x /= k, y /= k;
    sx = x, sy = y;
    return true;
}

// a float of the craft's settings ([craft + 0x37C]); 0 if there are none
float cfgF(u32 craft, u32 off) {
    const u32 cfg = rd32(craft + 0x37C);
    return cfg >= 0x7FC00000u && cfg < 0x81800000u ? rf(cfg + off) : 0.f;
}

// The game's response to the stick, measured with R2_MOUSEFLIGHT_STEPTEST (X-wing, Death Star
// Attack, level flight): stick units after the SDK's 15-unit dead zone -> deg/s. Left / right turns
// the heading about the world's vertical (+x: the heading falls, the nose goes right), up / down
// the elevation (-y, pulled back: nose up), at once (two frames after the stick, full rate within
// 0.1 s, nothing after it is let go). Linear to 58 units (30 / 24 deg/s), then steep to the
// maximum at 72 (the steep part from gyro.cpp's measurement; up / down there scaled from left /
// right to its 58 deg/s). The bank shown in a turn (about 0.53 deg per unit of left / right) does
// not count; a Z roll (A / D) is rolled back by the game itself (halving every 0.35 s).
struct Curve {
    float units, rate;
};
constexpr Curve kTurnCurve[] = {{0, 0}, {8, 3.7f}, {16, 7.7f}, {24, 11.7f}, {32, 15.8f}, {44, 21.9f}, {58, 30.3f},
                                {62, 42.f}, {65, 52.f}, {68, 60.f}, {71, 70.f}, {72, 71.7f}};
constexpr Curve kPitchCurve[] = {{0, 0}, {8, 3.0f}, {16, 6.2f}, {32, 12.7f}, {58, 24.3f},
                                 {62, 33.7f}, {65, 41.7f}, {68, 48.1f}, {71, 56.1f}, {72, 58.f}};
template <size_t N>
float rateFor(const Curve (&c)[N], float units) {  // deg/s for stick units (either sign)
    const float u = std::min(std::fabs(units), 72.f);
    for (size_t i = 1; i < N; i++)
        if (u <= c[i].units) return std::copysign(c[i - 1].rate + (c[i].rate - c[i - 1].rate) * (u - c[i - 1].units) / (c[i].units - c[i - 1].units), units);
    return std::copysign(c[N - 1].rate, units);
}
template <size_t N>
int unitsFor(const Curve (&c)[N], float rate) {  // stick units for deg/s (either sign), rounded
    const float r = std::min(std::fabs(rate), c[N - 1].rate);
    float u = 72.f;
    for (size_t i = 1; i < N; i++)
        if (r <= c[i].rate) {
            u = c[i - 1].units + (c[i].units - c[i - 1].units) * (r - c[i - 1].rate) / (c[i].rate - c[i - 1].rate);
            break;
        }
    const int n = int(std::lround(u));
    return rate < 0.f ? -n : n;
}
s8 rawFor(int units) { return units ? s8(units < 0 ? -(kStickDead + std::min(-units, kStickMax)) : kStickDead + std::min(units, kStickMax)) : s8(0); }

template <size_t N>
float unitsForF(const Curve (&c)[N], float rate) {  // stick units for deg/s (either sign), not rounded
    const float r = std::min(std::fabs(rate), c[N - 1].rate);
    float u = 72.f;
    for (size_t i = 1; i < N; i++)
        if (r <= c[i].rate) {
            u = c[i - 1].units + (c[i].units - c[i - 1].units) * (r - c[i - 1].rate) / (c[i].rate - c[i - 1].rate);
            break;
        }
    return rate < 0.f ? -u : u;
}

// The game's stick gate correction (0x7FC68254, read from its code): with both axes off centre it
// scales the stick's vector so that the octagon a real stick moves in (38 of 72 units on each axis
// at the diagonal) reaches the square's corners: by 1 + (square's edge / octagon's edge - 1) *
// (length / octagon's edge)^2 along the stick's direction, held at the square's edge. So 44 units
// on both axes is full on both, and 20 on both turns a quarter faster than 20 on each alone: sent
// as they are, diagonal moves were answered up to three times too strongly. gateUnshape turns what
// the game should get after its correction (a, b as fractions of full travel) into what to send.
void gateUnshape(float& a, float& b) {
    if (a == 0.f || b == 0.f) return;
    const float major = std::max(std::fabs(a), std::fabs(b)), t = std::min(std::fabs(a), std::fabs(b)) / major;
    const float oct = std::hypot(0.527778f / (0.527778f + 0.472222f * t), 0.527778f / (0.472222f + 0.527778f / t));
    const float sq = std::hypot(1.f, t), len = std::hypot(a, b), want = std::min(len, sq), c = sq / oct - 1.f;
    float lo = 0.f, hi = oct;  // the length to send: r * (1 + c * (r / oct)^2) = want
    for (int i = 0; i < 24; i++) {
        const float r = 0.5f * (lo + hi);
        (r * (1.f + c * (r / oct) * (r / oct)) < want ? lo : hi) = r;
    }
    const float k = 0.5f * (lo + hi) / len;
    a *= k, b *= k;
}
// the game's correction itself (a, b: the stick as sent -> as the game's controls take it)
void gateShape(float& a, float& b) {
    if (a == 0.f || b == 0.f) {
        a = std::clamp(a, -1.f, 1.f), b = std::clamp(b, -1.f, 1.f);
        return;
    }
    const bool na = a < 0.f, nb = b < 0.f, swapped = std::fabs(b) > std::fabs(a);
    float major = std::max(std::fabs(a), std::fabs(b)), minor = std::min(std::fabs(a), std::fabs(b));
    const float t = minor / major;
    const float oct = std::hypot(0.527778f / (0.527778f + 0.472222f * t), 0.527778f / (0.472222f + 0.527778f / t)), sq = std::hypot(1.f, t);
    const float len = std::hypot(major, minor), k = 1.f + (sq / oct - 1.f) * (len / oct) * (len / oct);
    major *= k, minor *= k;
    if (major > 1.f) minor /= major, major = 1.f;
    a = swapped ? minor : major, b = swapped ? major : minor;
    if (na) a = -a;
    if (nb) b = -b;
}
// what to send on one axis for the game's correction to give `want` there, the other axis sent as `other`
float gateSolve(float want, float other) {
    if (want == 0.f || other == 0.f) return want;
    float lo = 0.f, hi = std::fabs(want);  // (the correction only enlarges)
    for (int i = 0; i < 20; i++) {
        float a = 0.5f * (lo + hi), b = std::fabs(other);
        const float mid = a;
        gateShape(a, b);
        (a < std::fabs(want) ? lo : hi) = mid;
    }
    return std::copysign(0.5f * (lo + hi), want);
}

// The game's turn axes, read from its code (the craft's update 0x7FC36D38, the player's controls
// 0x7FC32440, the axis helpers 0x7FC3684C / 0x7FC36A2C; checked against the stick test's frames):
// the nose's motion in the world per deg/s of pulling back (pull) and of stick right (right).
// - Up / down turns about the level axis across the nose while the craft is upright (pure
//   elevation, whatever its bank), and about the craft's own left axis when it is upside down,
//   past 67 degrees of elevation (blended in from 60), or in the game's all-local mode (craft
//   +0x701: set past 42 degrees of elevation, kept until left / right is let go).
// - Left / right turns about the world's vertical, the other way round when upside down; with a
//   steep nose (sin^2 of the elevation 0.6 - 0.8, or 0.15 - 0.25 with up / down past half) about
//   the craft's own up axis (when craft +0x6FD is set), and in the all-local mode always.
struct ControlAxes {
    V3 pull, right;
};
ControlAxes controlAxes(V3 L, V3 U, V3 F, bool allLocal, bool blendTurn, float stickY) {
    const V3 H = norm(V3{F.z, 0.f, -F.x}, L);  // level, to the left
    const float h2 = F.x * F.x + F.z * F.z, st = std::min(F.y * F.y, 1.f);
    V3 aP = L;
    if (!allLocal && U.y >= 0.f) {
        if (h2 >= 0.25f) aP = H;
        else if (h2 > 0.15f) aP = norm(add(mul(H, (h2 - 0.15f) / 0.1f), mul(L, 1.f - (h2 - 0.15f) / 0.1f)), L);
    }
    const V3 base = mul(kUp, U.y < 0.f ? -1.f : 1.f);
    V3 aY = base;
    if (allLocal) aY = U;
    else if (blendTurn) {
        const bool gentle = st < 0.8f && std::fabs(stickY) <= 0.5f;
        const float lo = gentle ? 0.6f : 0.15f, hi = gentle ? 0.8f : 0.25f;
        if (st >= hi) aY = U;
        else if (st > lo) aY = norm(add(base, mul(sub(U, base), (st - lo) / (hi - lo))), base);
        if (dot(aY, U) < 0.f) aY = mul(aY, -1.f);
    }
    // (pulling back moves the nose toward the craft's top or straight up, stick right to the right:
    // F x axis. Up to version 28 the two signs were worked out from the level directions, which
    // are nothing with the nose straight up or down: there the turn's could come out reversed.)
    return {cross(F, aP), cross(F, aY)};
}

float physicalFraction(s8 raw) {
    const int a = std::abs(int(raw));
    return a <= kStickDead ? 0.f : std::copysign(std::min(1.f, float(a - kStickDead) / float(kStickMax)), float(raw));
}

// The craft whose wings R's click closes and opens again (their +0x17C handlers switch a byte
// and run a 1 s timer after it; their +0x2CC / +0x2D0 read the two as open / closed): where that
// byte is in the craft (not 0: the wings are open, or opening). 0: another craft.
u32 wingFlagOffset(u32 craft) {
    switch (rd32(craft + 0x80)) {       // the craft's class (its vtable)
    case 0x7FDC75B8u: return 0xC44;  // PLAYERcraftXWing (0x7FC64A84, 0x7FC64BEC)
    case 0x7FDBFAB8u: return 0x9F0;  // PLAYERcraftBWing (0x7FC4C8C0, 0x7FC4CA38)
    case 0x7FDC29ACu: return 0xA14;  // PLAYERcraftRudi (0x7FC56840, 0x7FC569D0)
    default: return 0;
    }
}

// R2_MOUSEFLIGHT_TEST="<s>:<dx>,<dy>;..." (tests): at those seconds of flight, mouse motion of
// that many pixels arrives as from the mouse
struct TestMove {
    double at;
    float dx, dy;
};
std::vector<TestMove> s_test;
void parseTest() {
    static bool parsed = false;
    if (parsed) return;
    parsed = true;
    const char* s = getenv("R2_MOUSEFLIGHT_TEST");
    while (s && *s) {
        TestMove t{atof(s), 0.f, 0.f};
        const char* c = strchr(s, ':');
        const char* semi = strchr(s, ';');
        if (c && (!semi || c < semi)) {
            t.dx = float(atof(c + 1));
            if (const char* comma = strchr(c, ','); comma && (!semi || comma < semi)) t.dy = float(atof(comma + 1));
            s_test.push_back(t);
        }
        s = semi ? semi + 1 : nullptr;
    }
    if (!s_test.empty()) logf("mouseflight", "test: %zu scripted mouse movements", s_test.size());
}

float smoothstep(float t) { return t * t * (3.f - 2.f * t); }
float wrapPi(float a) {
    while (a > kPi) a -= 2.f * kPi;
    while (a < -kPi) a += 2.f * kPi;
    return a;
}



}  // namespace

void setPhase(Phase p) { s_phase.store(int(p), std::memory_order_relaxed); }

void pointerMotion(float dx, float dy) {
    std::lock_guard lk(s_mu);
    s_pendingX += dx;
    s_pendingY += dy;
    if (dx != 0.f || dy != 0.f) s_moved = true;
}

void pointerButton(int b, bool down) {
    std::lock_guard lk(s_mu);
    if (b == 1) s_left = down;          // SDL_BUTTON_LEFT
    else if (b == 2) s_middle = down;   // SDL_BUTTON_MIDDLE
    else if (b == 3) s_right = down;    // SDL_BUTTON_RIGHT
}

Pointer pointerWanted() {
    const Phase p = Phase(s_phase.load(std::memory_order_relaxed));
    if (gfx::menuOpen() || gfx::launcherShowing()) return Pointer::AutoHide;  // (ImGui's layer has it)
    if (p == Phase::Flying && settings::get().mouseFlight) return Pointer::Relative;
    if (p == Phase::FrontEnd || p == Phase::Paused) return Pointer::Visible;
    return Pointer::AutoHide;
}

bool keyEvent(int scancode, bool pressed) {
    std::lock_guard lk(s_mu);
    bool* k = nullptr;
    bool flight = true;  // a key that steers (engages mouse flight like the mouse does)
    switch (scancode) {
    case SDL_SCANCODE_W: k = &s_keys.w; break;
    case SDL_SCANCODE_A: k = &s_keys.a; break;
    case SDL_SCANCODE_S: k = &s_keys.s; break;
    case SDL_SCANCODE_D: k = &s_keys.d; break;
    case SDL_SCANCODE_Q: k = &s_keys.q; break;
    case SDL_SCANCODE_E: k = &s_keys.e; break;
    case SDL_SCANCODE_C: k = &s_keys.look; break;
    case SDL_SCANCODE_LSHIFT: case SDL_SCANCODE_RSHIFT: k = &s_keys.boost, flight = false; break;
    case SDL_SCANCODE_LCTRL: case SDL_SCANCODE_RCTRL: k = &s_keys.brake, flight = false; break;
    default: return false;
    }
    if (!pressed) {
        *k = false;
        return false;  // (a release always passes: a key the game saw pressed lets go there too)
    }
    if (!s_keysOn || gfx::menuOpen()) return false;
    *k = true;
    if (flight) s_keyEngage = true;
    return true;
}

void keysCancelled() {
    std::lock_guard lk(s_mu);
    s_keys = Keys{};
}

namespace {
// (s_mu) the throttle back at the game's own speed
void throttleReset() {
    s_throttle = s_wepDwell = s_clickHold = s_clickGap = s_wepRepeat = 0.f;
    s_wep = s_wepSeenShut = s_wepWait = s_wingsOpenWanted = false;
    s_clickTries = 0;
}
}  // namespace

void gameFrame(u32 craft, double gameDt) {
    if (s_eyeRig > 0) --s_eyeRig;
    if (s_reticleAge < 1000) ++s_reticleAge;
    showEnd();  // (the craft's own matrix, if the HUD's draw did not put it back: no HUD this frame)
    parseTest();
    const settings::Settings& st = settings::get();
    const bool on = st.mouseFlight && craft && Phase(s_phase.load(std::memory_order_relaxed)) == Phase::Flying;
    std::unique_lock lk(s_mu);
    s_bankSet = false;  // (set again below if the autopilot steers this frame)
    if (s_gunAge < 1000) ++s_gunAge;  // (frames since the Falcon gun's update ran: GunAim)
    s_keysOn = on && st.mouseFlightKeys;
    s_camOn = on && st.mouseFlightCamera;
    if (!on) {
        if (s_engaged && s_log) logf("mouseflight", "idle (not flying)");
        s_flying = s_engaged = false;
        s_unitsX = s_unitsY = 0;
        s_roll = 0.f;
        s_pendingX = s_pendingY = 0.f;
        s_moved = s_keyEngage = false;
        s_left = s_right = s_middle = false;
        s_craft = 0;
        s_have = false;
        s_camInit = s_offsetInit = s_look = false;
        s_tow = 0.f, s_towOn = false;
        s_tail = 0.f, s_tailOn = false, s_tailAgo = 99.f;
        s_gunOn = s_gunInit = false;
        s_showInit = false;
        s_blend = 0.f;
        s_flightSecs = 0.0, s_lastLog = -1.0;
        // (the throttle stays where it is through the game's pause, and for nothing else)
        if (Phase(s_phase.load(std::memory_order_relaxed)) != Phase::Paused) throttleReset(), s_throttleCraft = 0;
        return;
    }
    const Frame cr = readCraft(craft);
    const V3 F = norm(cr.fwd);
    // the game's own step for this frame (GameFrameDelta): the turn rates follow its simulation
    const float dt = float(std::clamp(gameDt, 1.0 / 240.0, 1.0 / 20.0));
    s_showDt = dt, s_showDone = false;
    s_flightSecs += dt;
    for (const TestMove& t : s_test)
        if (t.at <= s_flightSecs && t.at > s_flightSecs - dt) {
            s_pendingX += t.dx, s_pendingY += t.dy, s_moved = true;
            logf("mouseflight", "test: mouse %+.0f, %+.0f at %.2f s", t.dx, t.dy, s_flightSecs);
        }
    // R2_MOUSEFLIGHT_STEPTEST: the sequence's step for this time, and the craft's whole matrix
    if (s_stepTestOn && !s_stepTestDone) {
        double at = s_flightSecs - 3.0;
        int idx = -1;
        for (size_t i = 0; i < kStepTest.size() && at >= 0.0; i++) {
            if (at < kStepTest[i].secs) {
                idx = int(i);
                break;
            }
            at -= kStepTest[i].secs;
        }
        if (s_flightSecs >= 3.0 && idx < 0) {
            s_stepTestDone = true;
            logf("mouseflight", "step test: done");
        }
        if (idx != s_stepIndex && idx >= 0)
            logf("mouseflight", "step test: step %d: x %d, y %d%s for %.2f s", idx, kStepTest[size_t(idx)].x, kStepTest[size_t(idx)].y,
                 kStepTest[size_t(idx)].z ? " with Z" : "", kStepTest[size_t(idx)].secs);
        s_stepIndex = s_stepTestDone ? -1 : idx;
        if (s_stepIndex >= 0 || s_flightSecs >= 2.5)
            logf("mouseflight", "step %.4f dt %.4f sent %d %d %d | left %.5f %.5f %.5f | up %.5f %.5f %.5f | fwd %.5f %.5f %.5f | pos %.2f %.2f %.2f",
                 s_flightSecs, dt, int(s_sentX), int(s_sentY), int(s_sentZ), cr.left.x, cr.left.y, cr.left.z, cr.up.x, cr.up.y, cr.up.z,
                 cr.fwd.x, cr.fwd.y, cr.fwd.z, cr.pos.x, cr.pos.y, cr.pos.z);
    }
    // R2_MOUSEFLIGHT_LOG=2: one line per frame with the aircraft, the camera and the crosshair as
    // the last frame showed them (to tell which pops): the nose's turn and the craft's step, the
    // camera's turn and its offset from the craft, the outer ring's place and step, the mouse
    const float noseTurn = s_have ? std::acos(std::clamp(dot(F, s_prevF), -1.f, 1.f)) / kDeg : 0.f;  // deg, this frame
    if (s_logFrames && s_have) {
        const u64 tb = tbNow();
        const float hostMs = s_probeTb ? float(double(tb - s_probeTb) / double(kTbClock) * 1000.0) : 0.f;
        s_probeTb = tb;
        const V3 step = sub(cr.pos, s_prevPos);
        const Probe& a = s_probe;
        const Probe& b = s_probePrev;
        const float camTurn = a.cam && b.cam ? std::acos(std::clamp(dot(norm(a.camF), norm(b.camF)), -1.f, 1.f)) / kDeg : -1.f;
        const float ringStep = a.ring && b.ring ? std::hypot(a.ringX - b.ringX, a.ringY - b.ringY) : -1.f;
        // (version 18: the whole transform - the game's own camera, the fighter's place on the
        // screen, the craft's position and axes - to tell a move of the fighter from a turn)
        logf("mouseflight", "probe host %.1f ms game %.1f ms | craft turn %.3f deg step %.2f | camera%s turn %.3f deg at %.2f back %.2f up %.2f side | ring %.4f %.4f step %.4f nose %.4f %.4f | mouse %.0f %.0f"
                            " | game camera %.2f back %.2f up %.2f side | fighter %s %.4f %.4f moved %.3f | shown %.2f deg behind, lost %d"
                            " | craft at %.3f %.3f %.3f left %.4f %.4f %.4f up %.4f %.4f %.4f fwd %.4f %.4f %.4f"
                            " | game's place %s %.3f left %.3f up %.3f ahead, pull %.3f | z can %d | angle %.4f %s | bombing %.2f, game camera %.1f deg below the nose, mode %u, tail view %.2f",
             hostMs, dt * 1000.f, noseTurn, std::sqrt(dot(step, step)), a.rig ? " rig" : a.cam ? " game" : " none", camTurn, a.back, a.up,
             a.side, a.ringX, a.ringY, ringStep, a.noseX, a.noseY, s_pendingX, s_pendingY, a.rawBack, a.rawUp, a.rawSide,
             a.fig ? "at" : "off", a.figX, a.figY, a.figMoved, s_showBehind, s_showLost, cr.pos.x, cr.pos.y, cr.pos.z, cr.left.x, cr.left.y, cr.left.z,
             cr.up.x, cr.up.y, cr.up.z, cr.fwd.x, cr.fwd.y, cr.fwd.z, a.drawn ? (s_eyeFixOff ? "used:" : "would be") : "none", a.drawnOff.x, a.drawnOff.y,
             a.drawnOff.z, a.pulled, int(s_zCan), s_ratio, s_angleHave ? "found" : "not yet", s_bomb, s_belowDeg, s_camMode, s_tail);
        s_probePrev = s_probe;
        s_probe.cam = s_probe.rig = s_probe.ring = s_probe.fig = s_probe.drawn = false;
        s_probe.pulled = 0.f;
    }
    // a new craft, or one that jumped (a respawn: the nose turned past 60 degrees or the craft
    // moved 300 units in one frame): start over from its nose, with the game's camera
    const V3 dp = sub(cr.pos, s_prevPos);
    const bool jumped = s_have && (dot(F, s_prevF) < 0.5f || dot(dp, dp) > 300.f * 300.f);
    if (craft != s_craft || !s_have || jumped) {
        if (s_have && s_log) logf("mouseflight", "%s: starting over", craft != s_craft ? "a new craft" : "the craft jumped");
        if (craft != s_throttleCraft || jumped) throttleReset();  // (not after a pause: the same craft, where it was)
        s_throttleCraft = craft;
        s_craft = craft;
        s_engaged = false;
        s_have = true;
        s_prevF = F, s_prevPos = cr.pos;
        s_pendingX = s_pendingY = 0.f;
        s_moved = s_keyEngage = false;
        s_camInit = s_look = false;
        s_offsetInit = false;  // (another craft: another camera distance)
        s_tow = 0.f, s_towOn = false;
        s_tail = 0.f, s_tailOn = false, s_tailAgo = 99.f;
        s_blend = 0.f;
        s_rateE = s_rateR = 0.f, s_keyPitch = s_keyYaw = 0.f, s_accX = s_accY = 0.f, s_prevInit = s_resting = false;
        s_zOn = s_bigY = s_freeBank = s_prevZ = false, s_zHold = s_rollRate = s_zPull = s_leadIn = s_rightDir = s_rightWait = 0.f;
        s_rollHeld = 0.f;
        s_bankRate = s_bankGive = s_bankDrift = 0.f, s_zTail = 0, s_bankGave = false;
    }
    s_flying = true;
    {  // (for the throttle, apply) the wings that R's click closes and opens
        const u32 flag = wingFlagOffset(craft);
        const bool shut = flag && rd8(craft + flag) == 0;
        if (shut != s_wingsShut && s_log) logf("mouseflight", "the craft's wings are %s", shut ? "closed or closing" : "open or opening");
        s_hasWings = flag != 0, s_wingsShut = shut;
        // the Imperial shuttle (PLAYERcraftShuttle): the byte is not 0 with its wings down or coming down, and the timer after it runs while they move
        s_shuttle = rd32(craft + 0x80) == kShuttleClass;
        const bool up = s_shuttle && rd8(craft + kShuttleWings) == 0;
        if (up != s_shuttleUp && s_log) logf("mouseflight", "the shuttle's wings are %s", up ? "up or folding" : "down or coming down");
        s_shuttleUp = up, s_shuttleStill = !s_shuttle || rf(craft + kShuttleWings + 4) == 0.f;
    }
    const Keys k = s_keys;
    if (s_disengage) {
        s_disengage = false;
        if (s_engaged) logf("mouseflight", "the controller's stick took over");
        s_engaged = false;
        s_moved = s_keyEngage = false;
        s_pendingX = s_pendingY = 0.f;
        s_look = false;
    }
    if ((s_moved || s_keyEngage || k.look) && !s_engaged) {
        s_engaged = true;
        s_aim = s_aimF = F;
        s_unitsX = s_unitsY = 0;
        s_rateE = s_rateR = 0.f, s_keyPitch = s_keyYaw = 0.f, s_accX = s_accY = 0.f, s_prevInit = s_resting = false;
        s_zOn = s_bigY = s_freeBank = s_prevZ = false, s_zHold = s_rollRate = s_zPull = s_leadIn = s_rightDir = s_rightWait = 0.f;
        s_rollHeld = 0.f;
        s_bankRate = s_bankGive = s_bankDrift = 0.f, s_zTail = 0, s_bankGave = false;
        logf("mouseflight", "engaged (heading %.1f, pitch %.1f); the craft's own limits: pitch %.1f .. %.1f, bank %.1f .. %.1f, steep %.1f",
             headingDeg(F), pitchDeg(F), cfgF(craft, 0x38), cfgF(craft, 0x3C), cfgF(craft, 0x48), cfgF(craft, 0x4C), cfgF(craft, 0x30));
    }
    s_moved = s_keyEngage = false;
    // the nose in the world (heading, elevation: the game's own stick axes)
    const float hN = std::atan2(F.x, F.z), eN = std::asin(std::clamp(F.y, -1.f, 1.f));
    s_prevF = F, s_prevPos = cr.pos;
    // the craft's roll as it shows, off level (+: its top toward the right)
    const V3 dFde{-std::sin(hN) * std::sin(eN), std::cos(eN), -std::cos(hN) * std::sin(eN)};  // the nose rising
    const V3 levelRight{-std::cos(hN), 0.f, std::sin(hN)};                                    // level, to the right
    const float shown = std::atan2(dot(cr.up, levelRight), dot(cr.up, dFde));
    // The rig's distance behind the craft and height: the fighter keeps its place on the screen.
    // The game's own camera swings and jumps in its own axes whenever the craft turns, rolls or
    // brakes (its height over its distance went from -0.06 to 0.30 in one flight); only at rest
    // behind a craft flying on steadily is it where the game means it for that craft, and that
    // differs from craft to craft (kRigRatioUnknown). The rig keeps the craft's own angle at any
    // distance; the distance follows the game's slowly.
    // The angle is taken while the game's camera is at rest: the craft neither turning nor rolling
    // (banked or not), the camera's distance and height standing still, no brake or boost lately,
    // the camera behind the craft and looking along its nose (not the camera a mission begins
    // with). The mean over the first kAngleTakeSecs of that is the craft's angle, kept for the
    // session for that craft; until it is found the rig uses kRigRatioUnknown.
    // (Versions 18 - 21 asked for level flight as well and took a running mean of the game's
    // camera until then: a flight that never flew level kept the camera straight behind the craft.
    // Version 22 used the first craft's angle for all.)
    if (s_haveGameCam && !s_cockpit) {
        // the craft's kind: its class and three of its settings' numbers (its turn, pull and roll rates)
        const u32 cfg = rd32(craft + 0x37C), cls = rd32(craft + 0x80);
        const u32 settings = cfg >= 0x7FC00000u && cfg < 0x81800000u ? rd32(cfg + 0x2C) ^ (rd32(cfg + 0x34) * 31u) ^ (rd32(cfg + 0x44) * 961u) : 0u;
        if (settings != s_angleSettings || cls != s_angleClass) {
            s_angleSettings = settings, s_angleClass = cls, s_angleHave = false, s_angleSum = s_angleSecs = 0.f, s_handlingMax = 0.f, s_quietSecs = 0.f;
            for (const CraftAngle& a : s_angles)
                if (a.settings == settings && a.cls == cls && a.ratio > 0.f) s_angle = a.ratio, s_angleSpeed = a.speed, s_angleHave = true;
        }
        const float raw = s_rawUp / std::max(s_rawBack, kCamMinBack);  // the game camera's height over its distance, in its own axes
        const V3 camF = norm(s_gameCamF), camU = norm(s_gameCamU);
        const float along = dot(F, camF), below = dot(F, camU) / std::max(along, 0.5f);  // the nose above the camera's line (tangent)
        const float angle = (raw + below) / std::max(1.f - raw * below, 0.5f);           // ... and against the craft's nose
        s_belowDeg = std::atan(below) / kDeg;
        const float rolled = s_prevInit ? std::fabs(std::remainder(shown - s_prevShown, 2.f * kPi)) / kDeg : 0.f;  // deg, this frame
        s_turnRate += ((noseTurn + rolled) / dt - s_turnRate) * std::min(1.f, dt / kAngleRateSmooth);
        s_calmSecs = s_turnRate < kAngleCalm ? s_calmSecs + dt : 0.f;
        s_settledSecs = std::fabs(s_rawBack - s_prevRawBack) < 0.03f && std::fabs(raw - s_prevRaw) < 0.0005f ? s_settledSecs + dt : 0.f;
        s_prevRawBack = s_rawBack, s_prevRaw = raw;
        const float handling = rf(craft + 0x6DC);  // (lower while some craft boost)
        s_handlingMax = std::max(s_handlingMax, handling);
        const bool braking = s_keys.brake || s_padBrake, boosting = s_keys.boost || s_padBoost || handling < 0.95f * s_handlingMax;
        s_padBrake = s_padBoost = false;
        s_quietSecs = braking || boosting ? 0.f : s_quietSecs + dt;
        // the game's own bombing view (kBombCameraMode): while the game's camera is in it. Not in free look.
        const u32 mgr = rd32(kCameraManagerPtr);
        s_camMode = mgr >= 0x7FC00000u && mgr < 0x81800000u && rd8(mgr + 0xE04) != 0 ? rd32(mgr + 0xA7C) : 0u;
        const bool bombOn = !s_look && s_camMode == kBombCameraMode;
        if (bombOn != s_bombOn) {
            logf("mouseflight", "bombing view %s; the game's camera (mode %u) is %.1f behind, %.2f up, looking %.1f degrees below the craft's nose; reticle %s", bombOn ? "on" : "off",
                 s_camMode, s_rawBack, s_rawUp, std::atan(below) / kDeg, s_reticleAge >= 3 ? "gone" : "drawn");
            s_bombOn = bombOn;
        }
        s_bomb = std::clamp(s_bomb + (s_bombOn ? dt : -dt) / kBombBlend, 0.f, 1.f);
        // the craft's own angle
        const float speed = rf(craft + 0xC0);
        const bool rest = s_calmSecs >= kAngleCalmSecs && s_settledSecs >= kAngleSettledSecs && s_quietSecs >= kAngleQuietSecs && std::fabs(s_rawSide) < 0.6f &&
                          s_rawBack > 12.f && s_rawBack < 90.f && angle >= 0.02f && angle <= 0.35f && along > kAngleAlong && !s_bombOn && below < kBombOut &&
                          s_camMode != kTailCameraMode;
        // (a craft may fly on faster for reasons the pad does not show, its camera further back and
        // its angle smaller: the angle of its slowest flight without the brake counts)
        if (rest && s_angleHave && speed < 0.9f * s_angleSpeed) s_angleHave = false, s_angleSum = s_angleSecs = 0.f;
        bool found = false;
        if (rest && !s_angleHave) {
            s_angleSum += angle * dt, s_angleSecs += dt;
            if (s_angleSecs >= kAngleTakeSecs) {
                s_angle = s_angleSum / s_angleSecs, s_angleSpeed = speed, s_angleHave = found = true;
                logf("mouseflight", "camera angle: the game's own camera rests %.2f above for %.1f behind this craft (class %08X, settings %08X, speed %.0f) and looks %.1f degrees below its nose: the rig's height over its distance is %.3f",
                     s_rawUp, s_rawBack, cls, settings, speed, std::atan(below) / kDeg, s_angle);
            }
        } else if (rest && speed < 1.1f * s_angleSpeed) {
            s_angle += (angle - s_angle) * std::min(1.f, dt / kAngleRefine), found = true;
        } else if (!s_angleHave) {
            s_angleSum = s_angleSecs = 0.f;
        }
        if (found) {
            CraftAngle* slot = nullptr;
            for (CraftAngle& a : s_angles)
                if (a.settings == settings && a.cls == cls) slot = &a;
            if (!slot) slot = &s_angles[s_angleNext++ % 16];
            *slot = {settings, cls, s_angle, s_angleSpeed};
        }
        const float target = s_angleHave ? s_angle : kRigRatioUnknown;
        if (!s_offsetInit) s_backF = std::min(s_rawBack, kBackMax), s_ratio = target, s_offsetInit = true, s_backSecs = 0.f;
        // The distance: the game camera's, slowly; not while that camera is neither behind and above
        // the craft nor in the bombing view, and not in the game's view with an enemy on the tail
        // nor for kTailAfter after it (the craft dead on the camera's line, 50 - 260 away; that
        // view has its own distance, below).
        // Until the distance is known for the craft (kBackKnown of the game's camera where it
        // belongs) it follows the game camera's quickly, wherever that camera is outside the tail
        // view. (It began as that camera's distance in the first frame and then waited for the
        // camera to be behind and above the craft: a mission begins with the camera sweeping
        // round the craft from close by, so the rig could begin 21 behind a craft the game's
        // camera rests 55 behind - the Falcon, in a flight where the tail view came 1 s after the
        // start and lasted 11 s - and was still there when that view ended.)
        const bool gameTail = s_camMode == kTailCameraMode;
        s_tailAgo = gameTail ? 0.f : std::min(s_tailAgo + dt, 99.f);
        const bool behind = (s_bombOn || raw >= 0.02f) && !gameTail && s_tailAgo > kTailAfter;
        if (s_backSecs < kBackKnown) {
            if (!gameTail && s_tailAgo > kTailAfter && s_camMode != kTowCameraMode) s_backF += (std::min(s_rawBack, kBackMax) - s_backF) * (1.f - std::exp(-dt / kBackQuick));
            if (behind) s_backSecs += dt;
        } else if (behind) {
            s_backF += (std::min(s_rawBack, kBackMax) - s_backF) * (1.f - std::exp(-dt / kBackSmooth));
        }
        const bool tailOn = gameTail;  // (the rig goes out with it in every level: in The Asteroid Field, where the enemies are on the tail by design, that is most of the flight, as in the game)
        s_ratio += (target - s_ratio) * (1.f - std::exp(-dt / kAngleSmooth));
        s_upF = s_ratio * s_backF;
        // The game's tow cable view (kTowCameraMode): with the snowspeeder's cable on a walker the
        // game's camera drops far back, to show the walker and the speeder's way round it (in a
        // flight: from 13 behind the speeder to 90 within 0.6 s, then 79 - 95 behind, 7 - 17 to its
        // side and 1 - 2 below its line, for the 13 s the cable was on). That camera is neither
        // behind and above the craft nor the bombing view, so the rig did not go with it (above)
        // and stayed 19 behind. Now the rig goes out to the game camera's distance while the game's
        // camera is in that mode, at the craft's own angle as ever and looking along the aim, and
        // comes back in when it ends. The rig's own distance (s_backF) waits meanwhile.
        const bool towOn = s_camMode == kTowCameraMode;
        if (towOn != s_towOn) {
            logf("mouseflight", "tow cable view %s; the game's camera (mode %u) is %.1f behind, %.2f up, %.2f to the side; the rig is %.1f behind", towOn ? "on" : "off", s_camMode,
                 s_rawBack, s_rawUp, s_rawSide, s_backF + (s_towBack - s_backF) * smoothstep(s_tow));
            if (towOn && s_tow <= 0.f) s_towBack = s_backF;
            s_towOn = towOn;
        }
        if (s_towOn) {
            const float there = std::clamp(s_rawBack, s_backF, kTowBackMax);
            s_towBack += (there - s_towBack) * (1.f - std::exp(-dt / (there > s_towBack ? kTowSmooth : kTowSmoothIn)));
        }
        s_tow = std::clamp(s_tow + (s_towOn ? dt : -dt) / kTowBlend, 0.f, 1.f);
        // The game's view with an enemy on the player's tail (kTailCameraMode; 0x7FC2DD04 runs it,
        // for 2 to 8 s at a time): 0x7FC1AB58 puts the game's camera 10 above the craft's line and
        // 20 + the enemy's distance behind the craft, looking at the craft, so the enemy is in the
        // picture's lower part, 20 ahead of the camera. In a flight it was 90% of the way out
        // there 0.85 s after the view began (to 95 - 264 behind) and back 0.9 s after it ended.
        // The rig did not go with it (above) and stayed 35 - 65 behind: the enemy was never shown.
        // Now the rig goes out to the game camera's distance and kTailBehind more while the game's
        // camera is in that mode, kTailUp above the craft's line (lower than at the craft's own
        // angle, which would have the enemy below the picture), looking along the aim as ever:
        // an enemy on the craft's tail is then in the picture's lower part while the aim is near
        // the craft's nose, and leaves it to the side when the aim is turned far from the nose.
        if (tailOn != s_tailOn) {
            logf("mouseflight", "tail view %s; the game's camera (mode %u) is %.1f behind, %.2f up, %.2f to the side; the rig is %.1f behind", tailOn ? "on" : "off", s_camMode,
                 s_rawBack, s_rawUp, s_rawSide, s_backF + (std::max(s_tailBack, s_backF) - s_backF) * smoothstep(s_tail));
            if (tailOn && s_tail <= 0.f) s_tailBack = s_backF;
            s_tailOn = tailOn;
        }
        if (s_tailOn) {
            const float there = std::clamp(s_rawBack + kTailBehind, s_backF, kTailBackMax);
            s_tailBack += (there - s_tailBack) * (1.f - std::exp(-dt / kTailSmooth));
        }
        s_tail = std::clamp(s_tail + (s_tailOn ? dt / kTailBlend : -dt / kTailBlendOut), 0.f, 1.f);
    }
    if (s_cockpit) s_tail = 0.f, s_tailOn = false;  // (the cockpit's view is the game's own)
    // the rig's camera blends in once engaged, out when the stick takes over
    s_blend = std::clamp(s_blend + (s_engaged && s_camOn && !s_cockpit ? dt / kBlendIn : -dt / kBlendOut), 0.f, 1.f);
    const float camA = 1.f - std::exp(-kCamSmooth * dt);
    if (!s_engaged || !s_camInit) {
        // until engaged the rig sits on the game's camera, so the blend starts from its view
        s_camF = s_haveGameCam ? norm(s_gameCamF) : F;
        s_camUp = kUp;
        s_camInit = true;
    }
    if (!s_engaged) {
        s_unitsX = s_unitsY = 0;
        s_roll = 0.f;
        s_pendingX = s_pendingY = 0.f;
        return;
    }
    // the rig's axes, and which way they show on the screen (a point ahead of the camera nudged
    // along each)
    V3 camL, camU;
    frameFor(s_camF, s_camUp, camL, camU);
    const V3 camR = mul(camL, -1.f);
    {
        const V3 base = add(cr.pos, mul(s_camF, kRingDistance));
        float bx, by, x, y;
        if (project(base, bx, by)) {
            if (project(add(base, mul(camR, 5.f)), x, y) && std::fabs(x - bx) > 1e-5f) s_rightSign = x > bx ? 1.f : -1.f;
            if (project(add(base, mul(camU, 5.f)), x, y) && std::fabs(y - by) > 1e-5f) s_upSign = y > by ? 1.f : -1.f;
        }
    }
    // the mouse turns the aim (or, C held, the free look) about the camera's axes (MouseFlight's
    // mouseAim.Rotate(cam.right / cam.up)): right = right on the screen, forward = up
    if (k.look && !s_look) {
        s_look = true;
        s_lookDir = s_aim;  // (from the aim: the camera keeps turning toward it, no dead stop)
    } else if (!k.look && s_look) {
        s_look = false;  // (the rig turns back to the aim)
    }
    const float kpx = kAimDegPerPx * kDeg * float(std::clamp(st.mouseFlightSpeed, 25, 400)) / 100.f;
    const float mx = s_pendingX * kpx, my = (st.mouseFlightInvertY ? s_pendingY : -s_pendingY) * kpx;
    s_pendingX = s_pendingY = 0.f;
    // The Falcon's gun (the level Death Star Escape): the game does not fly a craft by the stick
    // there, it aims the gun with it. While the gun's update runs (GunAim, below), the mouse turns
    // the gun's aim by the same angle as it turns the aim in flight, and nothing is steered.
    {
        const bool gun = !s_gunOff && s_gunAge <= 3;
        if (gun != s_gunOn) {
            logf("mouseflight", "the Falcon's gun: %s", gun ? "the mouse aims it" : "no longer there");
            s_gunOn = gun, s_gunInit = false, s_gunMovePitch = s_gunMoveYaw = 0.f, s_gunSeenYaw = s_gunSeenPitch = 0.f;
            s_aim = F, s_look = false;  // (the aim back on the nose for when the craft is flown again)
        }
        if (gun) {
            s_gunDt = dt;
            s_gunMoveYaw += s_gunSignYaw * mx / kDeg, s_gunMovePitch += s_gunSignPitch * my / kDeg;
            // Which way the gun's angles turn the view: + yaw to the left, + pitch down. (The pitch
            // was taken as + up from the game's code. In both flights with the gun the game's
            // camera said otherwise, and the check below turned it round - after the 1 - 2 s of
            // aiming it needs, once in every run of the game: the gun's up and down were the wrong
            // way round for the first seconds.) If the game's camera says otherwise for long enough (the gun 2
            // degrees and more off its middle, the view turned the other way with it), the other
            // way is taken from then on.
            if (s_haveGameCam) {
                const V3 look = norm(s_gameCamF);
                const float right = -std::asin(std::clamp(dot(look, cr.left), -1.f, 1.f)) / kDeg, up = std::asin(std::clamp(dot(look, cr.up), -1.f, 1.f)) / kDeg;
                if (std::fabs(s_gunCurYaw) > 2.f && std::fabs(right) > 1.f) s_gunSeenYaw += (s_gunCurYaw * right > 0.f ? 1.f : -1.f) * dt;
                if (std::fabs(s_gunCurPitch) > 2.f && std::fabs(up) > 1.f) s_gunSeenPitch += (s_gunCurPitch * up > 0.f ? 1.f : -1.f) * dt;
                const float signYaw = s_gunSeenYaw > 1.f ? 1.f : s_gunSeenYaw < -1.f ? -1.f : s_gunSignYaw;
                const float signPitch = s_gunSeenPitch > 1.f ? 1.f : s_gunSeenPitch < -1.f ? -1.f : s_gunSignPitch;
                if (signYaw != s_gunSignYaw || signPitch != s_gunSignPitch) {
                    logf("mouseflight", "the Falcon's gun: by the game's camera a look to the right is yaw %+.0f and a look up is pitch %+.0f", signYaw, signPitch);
                    s_gunSignYaw = signYaw, s_gunSignPitch = signPitch;
                }
            }
            if (s_logFrames)
                logf("mouseflight", "gun frame %.3f: the mouse aims pitch %.2f yaw %.2f (moves waiting %.2f %.2f), the gun is at %.2f %.2f; the game's camera looks %.3f %.3f %.3f", dt, s_gunPitch,
                     s_gunYaw, s_gunMovePitch, s_gunMoveYaw, s_gunCurPitch, s_gunCurYaw, s_gameCamF.x, s_gameCamF.y, s_gameCamF.z);
            s_unitsX = s_unitsY = 0;
            s_roll = 0.f;
            return;
        }
    }
    V3& moved = s_look ? s_lookDir : s_aim;
    const float turnX = s_look ? mx * kLookSpeed : mx, turnY = s_look ? my * kLookSpeed : my;
    const int steps = std::max(1, int(std::ceil(std::max(std::fabs(turnX), std::fabs(turnY)) / kMouseStep)));
    for (int i = 0; i < steps; i++) {
        moved = nudge(moved, mul(camR, s_rightSign), turnX / float(steps));
        moved = nudge(moved, mul(camU, s_upSign), turnY / float(steps));
    }
    // Does the game roll the craft with Z now? Its controls (0x7FC32440 at 0x7FC32BD8) do only if
    // - the button bound to the roll (the craft's input, [craft + 0x380] + 0xE4; Z = 0x10 as set up at
    //   0x7FC49600) is held. The snowspeeder's class clears that binding (0x7FC5F808): it has no
    //   roll at all, and Z with the stick turns it as the stick alone does. Up to version 22 the
    //   roll back level was flown with Z all the same: every 0.7 s a burst of the stick that turned
    //   the speeder's nose by a degree and more (the twitching), and A / D turned it hard.
    // - the craft's state (+0x370) is not 6, and
    // - the craft says so (vtable +0x170 = 0x7FC33104: the float at +0x71C above 2; it is 0 when a
    //   mission starts and passed 2 some 2 - 3 s in).
    // Without it A / D do not roll the craft (on a craft with no roll they turn it as Q / E do),
    // and a craft whose bank is left to the game (R2_MOUSEFLIGHT_NO_BANK) is levelled by the game
    // itself (the stick at rest, below).
    const u32 input = rd32(craft + 0x380);
    const u32 rollBound = input >= 0x7FC00000u && input < 0x81800000u ? rd32(input + 0xE4) : 0x10u;
    const bool noRoll = (rollBound & 0x10u) == 0;
    s_zCan = !noRoll && rd32(craft + 0x370) != 6 && rf(craft + 0x71C) > 2.f;
    s_zWorks = s_zCan && !s_zLevelOff;
    // The bank is given to the craft directly (at "The bank" below) while the game's controls are
    // seen to run for it, whether or not the game rolls it with Z. (Until version 30 only for a
    // craft the game rolls with Z: the snowspeeder, which has no roll, kept the game's banking and
    // was levelled by the game with the stick at rest. Its bank limits are 35 degrees, so it banks
    // to 32.)
    s_bankWorks = !s_zLevelOff && !s_bankOff && !s_stepTestOn && s_bankAge <= 3;
    s_pitchLo = cfgF(craft, 0x38), s_pitchHi = cfgF(craft, 0x3C);
    if (!(s_pitchLo < 0.f && s_pitchHi > 0.f)) s_pitchLo = -360.f, s_pitchHi = 360.f;  // (not a pitch's limits: none)
    if (s_bankAge < 1000) ++s_bankAge;
    // (if the roll rate the craft was given is no longer there, something took it away after the
    // controls: the craft did not roll by it, and the bank's change says nothing about its drift)
    if (s_bankGave && std::fabs(rf(craft + 0x464) - s_bankGiven) > 0.01f) s_bankGave = false;
    // W / S and Q / E add to the mouse, as in War Thunder: they never move the aim or the camera.
    // Q / E, held, shift the point the autopilot flies the nose to off the aim to the left / right
    // (by kKeyYawOff); let go, it comes back.
    // W / S (this branch): held, they keep turning the nose toward the craft's bottom / top as it
    // shows (rolled 90 degrees, pulling back turns it sideways in the world, as a plane would) at
    // kKeyPitchRate, for as long as they are held - a whole loop if held that long. The pull of
    // the aim along that way is off meanwhile; to the craft's sides the nose is still kept on the
    // aim while the aim is near (kKeyNear .. kKeyFar). Let go, the nose flies back to the aim.
    // (On the main branch they hold the nose 10 degrees off the aim instead.)
    // All come in and go out over kKeyEase. With A / D (a roll) W / S go to the game's own up /
    // down, which the game takes craft-relative while it rolls.
    const float pitchKey = float(k.s) - float(k.w), rollKeyDown = noRoll ? 0.f : float(k.d) - float(k.a);
    const float yawKey = std::clamp(float(k.e) - float(k.q) + (noRoll ? float(k.d) - float(k.a) : 0.f), -1.f, 1.f);
    const float ease = dt / kKeyEase;
    s_keyPitch += std::clamp((s_look ? 0.f : pitchKey) - s_keyPitch, -ease, ease);
    s_keyYaw += std::clamp((s_look ? 0.f : yawKey) - s_keyYaw, -ease, ease);
    if (s_cockpit && !s_look) {  // the game's camera follows the nose: keep the aim in view
        const float ang = std::acos(std::clamp(dot(s_aim, F), -1.f, 1.f));
        if (ang > kCockpitCone) s_aim = turnToward(F, s_aim, kCockpitCone / ang);
    }
    // the camera rig looks along the aim (or the free look), catching up with MouseFlight's
    // damping; its up eases to the horizon's unless it looks nearly straight up or down
    s_camF = turnToward(s_camF, s_look ? s_lookDir : s_aim, s_look ? 1.f - std::exp(-kLookSmooth * dt) : camA);
    s_camUp = turnToward(s_camUp, std::fabs(s_camF.y) <= 0.9f ? kUp : camU, camA);
    s_aimF = turnToward(s_aimF, s_aim, 1.f - std::exp(-dt / kAimSmooth));
    const float slow = 100.f / float(std::clamp(st.mouseFlightResponse, 25, 400));
    const float tau = kTau * slow, inertia = kInertia * slow;
    const float maxTurn = rateFor(kTurnCurve, 72.f), maxPitch = rateFor(kPitchCurve, 72.f);
    // [aim-begin] (the test harness compiles the lines from here to [aim-end] as they are)
    // The autopilot (MouseFlight's RunAutopilot): where the aim is off the nose, as the nose moves
    // (up and to the right), closed over kTau; plus the keys; limited to what the game can turn;
    // through kInertia below (MouseFlight's plane has mass, the game has none).
    // Where the aim is off the nose is taken two ways:
    // - By heading and elevation (the game's own stick axes, a turn and a climb): the aim's heading
    //   off the nose's, as far as the nose moves for it at its elevation, and its elevation off the
    //   nose's. An aim far to the side is then a level turn, as the game turns; the turn keeps its
    //   side within 20 degrees of straight behind.
    // - Along the shortest way from the nose to the aim (a great circle).
    // For an aim near the nose and neither near straight up or down the two are the same, and the
    // first is used. Toward straight up and down the first breaks down: a heading is no
    // direction there (the smallest move of the nose or the aim swings it by tens of degrees), and
    // up to version 28, which used it alone with the aim held at 85 degrees, the nose could not be
    // flown past some 80 degrees: in a flight the heading's error went from 14 to 61 degrees in a
    // quarter of a second with the nose at 81 and the elevation's error asked the nose back down.
    // So with the nose or the aim past kPolarFrom the second comes in, and past kPolarFull it is
    // used alone: the nose goes straight for the aim, over the top if that is the way.
    const float aimElev = std::asin(std::clamp(s_aimF.y, -1.f, 1.f));
    const float polarT = std::clamp((std::max(std::fabs(aimElev), std::fabs(eN)) - kPolarFrom) / (kPolarFull - kPolarFrom), 0.f, 1.f);
    const float polar = polarT * polarT * (3.f - 2.f * polarT);
    const float hA = std::atan2(s_aimF.x, s_aimF.z), eA = std::clamp(aimElev, -kAimMaxElev, kAimMaxElev);
    float eH = wrapPi(hA - hN);
    if (std::fabs(eH) > 160.f * kDeg && eH * s_turnSide < 0.f) eH = std::copysign(std::fabs(eH), s_turnSide);
    if (std::fabs(eH) < 150.f * kDeg) s_turnSide = eH >= 0.f ? 1.f : -1.f;
    const float eE = eA - eN;
    const float cE = std::max(std::cos(eN), 0.1f);
    const V3 toAim = sub(s_aimF, mul(F, dot(s_aimF, F)));
    const float toAimLen = std::sqrt(dot(toAim, toAim)), aimAngle = std::atan2(toAimLen, dot(s_aimF, F));
    const V3 toAimDir = toAimLen > 1e-4f ? mul(toAim, 1.f / toAimLen) : cr.up;  // (straight behind: over the craft's top)
    const float gE = dot(toAimDir, dFde) * aimAngle, gR = dot(toAimDir, levelRight) * aimAngle;
    const float offE = (eE + (gE - eE) * polar) / kDeg, offR = (-eH * cE + (gR + eH * cE) * polar) / kDeg;  // deg: up, to the right
    // the keys: Q / E level to the right, toward straight up and down (where nothing is level)
    // toward the craft's own right; W / S toward the craft's top as it shows
    const float topE = std::cos(shown), topR = std::sin(shown);
    float yawE = -topR * polar, yawR = 1.f + (topE - 1.f) * polar;
    if (const float l = std::hypot(yawE, yawR); l > 0.2f) yawE /= l, yawR /= l;
    else yawE = 0.f, yawR = 1.f;
    const float keyE = yawE * s_keyYaw * kKeyYawOff, keyR = yawR * s_keyYaw * kKeyYawOff;  // deg as the nose moves: up, to the right
    const float held = std::fabs(s_keyPitch);
    const float along = (offE + keyE) * topE + (offR + keyR) * topR, across = -(offE + keyE) * topR + (offR + keyR) * topE;  // deg: toward the craft's top, its right
    const float nearAim = std::clamp((kKeyFar - aimAngle) / (kKeyFar - kKeyNear), 0.f, 1.f);
    const float wAlong = (1.f - held) * along / tau + s_keyPitch * kKeyPitchRate;
    const float wAcross = (1.f - held * (1.f - nearAim)) * across / tau;
    float wE = wAlong * topE - wAcross * topR, wR = wAlong * topR + wAcross * topE;
    // A craft with pitch limits of its own (the snowspeeder: 35 degrees up and down). The game's
    // rate limiter drops the pitch rate whole in a frame that starts at or past a limit; flown
    // into one in a turn - which pulls the nose off the limit again where the game turns the craft
    // about its own up axis - the nose went 0.4 degrees there and back every other frame in the
    // model of the game's controls. So the nose is flown no closer to a limit than kPitchInside,
    // and eased up to that; the aim and the keys may ask for more.
    if (s_pitchHi < 89.f) wE = std::min(wE, (s_pitchHi - kPitchInside - eN / kDeg) / tau);
    if (s_pitchLo > -89.f) wE = std::max(wE, (s_pitchLo + kPitchInside - eN / kDeg) / tau);
    const float flyE = wE * tau, flyR = wR * tau;  // deg: the point the nose is flown to, off the nose (up, to the right; the keys in it)
    // (the turn about the world's vertical moves the nose less the steeper it is; toward straight up
    // and down the turn is about the craft's own axis, and both parts are taken down together so
    // that the nose keeps its way)
    const float maxR = maxTurn * (cE + (1.f - cE) * polar);
    if (const float over = std::max(std::fabs(wE) / maxPitch, std::fabs(wR) / maxR); over > 1.f) {
        const float keep = 1.f + (1.f / over - 1.f) * polar;
        wE *= keep, wR *= keep;
    }
    const float wantE = std::clamp(wE, -maxPitch, maxPitch), wantR = std::clamp(wR, -maxR, maxR);
    // [aim-end]
    // [steer-begin] (the test harness compiles the lines from here to [steer-end] as they are)
    // The nose's motion asked for is kept as a vector in the world and its parts up and to the right
    // are taken from it each frame: near straight up and down "up" and "to the right" turn about
    // the nose with every small move of it, and parts kept from the last frame pointed elsewhere.
    if (s_prevInit) {
        const V3 kept = sub(s_rateV, mul(F, dot(s_rateV, F)));
        s_rateE = dot(kept, dFde), s_rateR = dot(kept, levelRight);
    }
    const bool blendTurn = rd8(craft + 0x6FD) != 0;
    // the roll about the nose last frame: the craft's top against where it was (taken along with
    // the nose). Not the change of its roll off level: that one jumps near straight up and down.
    const float shownStep = [&] {
        const V3 was = sub(s_steerU, mul(F, dot(s_steerU, F)));
        return s_prevInit && dot(was, was) > 1e-6f ? std::atan2(dot(cross(was, cr.up), F), dot(was, cr.up)) : 0.f;
    }();
    const float sh = shown + 2.f * shownStep, csh = std::cos(sh), ssh = std::sin(sh);  // the roll when this frame's stick is answered
    // sin^2 of the nose's elevation when this frame's stick is answered, two frames on. The game
    // sets its all-local mode past 0.45 (42 degrees) as it takes the stick, so with the elevation
    // of this frame the two frames across that line were steered for the wrong axes (the nose's
    // motion jumped by 30 - 50 deg/s there and back).
    const float steep = [&] {
        const float y = std::sin(std::clamp(eN + 2.f * (s_prevInit ? eN - s_prevE : 0.f), -0.5f * kPi, 0.5f * kPi));
        return y * y;
    }();
    const bool allLocal = rd8(craft + 0x701) == 1 || (blendTurn && steep > 0.45f);
    int ux = 0, uy = 0;
    float wp = 0.f, wy = 0.f;
    bool against = false;
    const float ia = 1.f - std::exp(-dt / inertia);
    // The roll: A / D, and by itself back upright when the craft is left upside down. It is the
    // game's Z with the stick's left / right. The game's code (0x7FC32440) makes its rate the turn's
    // response to the stick, times 1 to 3 growing over the first half second Z is held, and gives no
    // turn while Z is held. With the whole stick sent at once the roll started at 63 deg/s in one
    // frame and stopped from up to 176 deg/s in one frame, and the game's own roll back from upside
    // down (the stick at rest) started at 190 - 320 deg/s the other way: a pop at every press and
    // release. So the roll's rate is led up and down (kRollAccel, kRollDecel) with a part of the
    // stick, Z stays held until the roll has stopped, and the roll back upright is flown the same way.
    // So is the roll back level: the game levels the craft by itself only with the stick exactly at
    // rest, and then starts at twice the bank per second in one frame (150 deg/s from 75 degrees),
    // and in places moves the nose as well. The stick therefore never rests now (with nothing to do
    // it holds 1 unit, which the game ignores but for holding the bank), unless the game does not
    // roll the craft with Z now (s_zCan; A / D do nothing then).
    // When the roll back level is flown. The game gives no turn while Z is held, only the pull about
    // the craft's own axis: the part of what is asked that lies across the craft's top is left undone
    // meanwhile. Up to version 28 the roll began once nearly nothing was asked (kRestSettle, the nose
    // within 0.1 degrees of the aim) and stopped as soon as a little was (kRestWake, 0.4 degrees):
    // with a hand on the mouse that is rare. In a flight of 7 minutes the craft was banked with the
    // nose within 2 degrees of the aim for 86 s and rolling level for 9 s of them; of 186 turns it
    // came level after 13 (the craft flew on banked for seconds, then levelled in 0.3 - 0.5 s at up
    // to 135 deg/s). Now, banked past kLevelBusy, it begins as soon as little is asked across the
    // craft's top (kLevelInLat: the nose within half a degree to that side) and not much at all
    // (kLevelIn), and goes on until clearly more is (kLevelOutLat, kLevelOut); its rate is a part
    // of the bank per second (kLevelEase, at most kLevelMax), so it starts at once and eases out,
    // as War Thunder's does. A smaller bank waits for nearly nothing asked as before: the game
    // itself banks the craft by a few degrees in a slow turn, and rolling that level while the
    // aim is dragged slowly made the wings dip every few seconds (and held the turn up each time).
    // A craft the game does not roll with Z is levelled by the game with the stick at rest, which
    // steers nothing at all: for it the old limits stay.
    // A / D as it counts: a tap shorter than the lead-in to its roll (below) or than kRollMinOn of
    // Z still rolls for that long (otherwise it only made the turn stop and start again).
    if (!s_zCan) s_rollHeld = 0.f;
    else if (rollKeyDown != 0.f) s_rollHeld = rollKeyDown;
    else if (s_zOn ? s_zHold >= kRollMinOn : s_leadIn <= 0.f) s_rollHeld = 0.f;
    const float rollKey = s_rollHeld;
    const bool upsideDown = cr.up.y < 0.f;
    // Past 60 degrees up or down "level" and "upright" mean little, and straight up or down nothing
    // (the craft's top is below the horizon as often as above it): no roll back upright or level
    // begins there, and past 67 degrees one under way ends. (A flight: the nose at 75 degrees, the
    // craft's top just below the horizon - a roll back upright of 30 degrees at 137 deg/s.)
    const bool steepNose = F.y * F.y > 0.75f, steeperNose = F.y * F.y > 0.85f;
    const float asked0 = std::hypot(s_rateE, s_rateR);  // deg/s asked of the nose (last frame's)
    const float allWant = std::hypot(wantE, wantR);
    const float latWant = -wantE * ssh + wantR * csh, latAsked = -s_rateE * ssh + s_rateR * csh;  // deg/s across the craft's top
    if (!s_zCan) s_zOn = false;  // (the game rolls no more: Z would only stop the turn)
    s_rightWait = std::max(0.f, s_rightWait - dt);
    // (No roll back upright begins while the craft is being pulled through - much asked, kRightIn,
    // and that along its own up / down: the roll turns the pull with the craft. Begun in the
    // middle of a loop, the craft upside down on its way down the far side, it left the nose 27
    // degrees behind the aim, and a second roll followed on the way back up.)
    const bool pulledThrough = allWant >= kRightIn && std::fabs(latWant) < 0.5f * allWant;
    if (rollKey != 0.f || !s_zWorks || steeperNose) s_rightDir = 0.f;
    else if (s_rightDir == 0.f && upsideDown && !steepNose && s_rightWait <= 0.f && !pulledThrough) s_rightDir = shown > 0.f ? -1.f : 1.f, s_rightSecs = 0.f;
    if (s_bankWorks) {
        s_resting = false;  // (the bank is given to the craft directly, below: no roll back level with Z)
    } else {
        if (s_resting) {
            const bool more = s_zWorks ? std::fabs(latWant) > kLevelOutLat || allWant > kLevelOut : asked0 > kRestWake;
            if (rollKey != 0.f || upsideDown || steeperNose || more || std::fabs(s_zWorks ? sh : shown) < kLevelDone) s_resting = false;
        } else if (rollKey == 0.f && !upsideDown && !steepNose && std::fabs(shown) > kLevelFrom) {
            const bool busy = s_zWorks && std::fabs(shown) > kLevelBusy && std::fabs(latWant) < kLevelInLat && std::fabs(latAsked) < kLevelInLat && allWant < kLevelIn;
            if (busy || (asked0 < kRestSettle && allWant < kRestSettle)) s_resting = true;
        }
    }
    // A steep dive. The game turns about the craft's own up axis with a steep nose only while the
    // nose is above the horizon (craft +0x6FD: in the flights' logs it is set above the horizon and
    // clear below it, changing within 2 degrees of level). Below, the turn stays about the world's
    // vertical: near straight down that moves the nose by the cosine of its elevation only (a
    // tenth at 84 degrees), and what does move it there is the pull, along the craft's own up and
    // down. So with the nose that steep and something asked across the craft's top, the craft is
    // rolled (Z) until its top - or its bottom, if that is nearer - points the way the nose is
    // asked to go, and the pull takes it there, as a plane would. (Without it, in the model of the
    // game's controls, the nose stopped 3 degrees to the side of an aim near straight down and
    // crept on at 1 deg/s; an aim straight down from level flight was reached either way.)
    {
        const ControlAxes ax = controlAxes(cr.left, cr.up, F, allLocal, blendTurn, 0.f);
        const float reach = std::sqrt(dot(ax.right, ax.right));  // the nose's motion per deg/s of turn
        if (rollKey != 0.f || !s_zWorks || s_rightDir != 0.f || s_resting || reach > (s_diveOn ? kDiveReachOut : kDiveReach)) s_diveOn = false;
        else if (s_diveOn ? std::fabs(latWant) < kDiveOut : std::fabs(latWant) > kDiveIn) s_diveOn = !s_diveOn;
    }
    float rollTarget = 0.f;  // deg/s (+: to the right)
    {
        const float full = kRollBase * (1.f + 2.f * std::clamp((s_zHold + dt) / 0.5f, 0.f, 1.f));  // the whole stick's roll now
        if (rollKey != 0.f) rollTarget = rollKey * full;
        else if (s_diveOn) {
            float off = std::atan2(latWant, wantE * csh + wantR * ssh);  // the way asked off the craft's top (+: toward its right)
            // (its bottom instead if that is nearer by 20 degrees or more - not by less: with the way
            // asked straight to one side the choice would change every frame, and the roll with it)
            s_diveTop = std::fabs(off) <= (s_diveTop ? 100.f : 80.f) * kDeg;
            if (!s_diveTop) off -= std::copysign(kPi, off);
            rollTarget = std::clamp(kDiveRoll * off / kDeg, -full, full);
        } else if (s_resting && s_zWorks) {
            // back level (also straight on from a roll back upright): at kLevelEase of the bank per
            // second, no faster than kLevelMax; never below what the smallest stick rolls, so it ends
            const float bank = std::fabs(sh) / kDeg;
            s_rightDir = 0.f;
            rollTarget = -std::copysign(std::clamp(kLevelEase * bank, kLevelMin, std::min(kLevelMax, full)), sh);
        } else if (s_rightDir != 0.f) {
            s_rightSecs += dt;
            const float left = (std::fabs(shown) - kUpright) / kDeg;  // degrees still to roll
            if (left <= 0.f) s_rightDir = 0.f;
            else if (s_rightSecs > kRightMax) s_rightDir = 0.f, s_rightWait = 3.f;  // (the game does not roll it: steer as it is for a while)
            else rollTarget = s_rightDir * std::min(full, std::sqrt(2.f * kRollDecel * left));
        }
    }
    const bool levelling = s_resting && s_zWorks && rollKey == 0.f;
    const bool zWanted = rollKey != 0.f || s_rightDir != 0.f || levelling || s_diveOn;
    if (zWanted && !s_zOn) {
        // The game gives no turn while it rolls, so a turn under way would stop dead (up to 58 deg/s
        // in one frame). The nose's sideways motion (across the craft's up) is led out first, below;
        // Z goes down once it is slow, or after kLeadInMax.
        const float lat = -s_rateE * ssh + s_rateR * csh;
        if (std::fabs(lat) > kLeadInRate && s_leadIn < kLeadInMax) {
            s_leadIn += dt;
        } else {
            // (from the rate the craft will be rolling at already when Z is answered - the banking of
            // the turn last sent, no more than it rolls now - if that is the way asked. With the bank
            // given directly: from the rate given, either way, as far as the stick with Z can roll at
            // its start; the roll's rate is then led from there, below.)
            const float now = shownStep / dt / kDeg, banking = 0.8f * s_turnSent[0];
            s_zOn = true, s_zHold = 0.f;
            if (s_bankWorks)
                s_rollRate = std::clamp(s_bankRate, -kRollBase, kRollBase);
            else
                s_rollRate = now * rollTarget > 0.f && banking * rollTarget > 0.f
                                 ? std::copysign(std::min({std::fabs(now), std::fabs(banking), std::fabs(rollTarget)}), rollTarget)
                                 : 0.f;
        }
    }
    if (s_zOn) {
        // the rate toward its target: slowing at kRollDecel, speeding up at kRollAccel (kLevelAccel back level)
        const bool same = (rollTarget > 0.f) == (s_rollRate > 0.f) && rollTarget != 0.f;
        const float up = (levelling ? kLevelAccel : kRollAccel) * dt;
        if (s_rollRate != 0.f && (!same || std::fabs(rollTarget) < std::fabs(s_rollRate)))
            s_rollRate = std::copysign(std::max(same ? std::fabs(rollTarget) : 0.f, std::fabs(s_rollRate) - kRollDecel * dt), s_rollRate);
        else
            s_rollRate += std::clamp(rollTarget - s_rollRate, -up, up);
        if (!zWanted && std::fabs(s_rollRate) < kRollStop) {
            // The roll is over: Z is let go. Only the pull (about the craft's own axis) moved the nose
            // while it rolled; the autopilot carries on from that motion (through kInertia), so the
            // turn comes back in smoothly and the pull does not drop in one frame.
            s_zOn = false;
            s_rateE = s_zPull * csh, s_rateR = s_zPull * ssh;
        }
    }
    if (!s_zOn) s_zHold = 0.f, s_rollRate = 0.f;
    if (!zWanted) s_leadIn = 0.f;
    if (s_zOn) {
        // Z with the stick: left / right rolls; up / down pitches about the craft's own axis while Z
        // is held, so the part of what is asked (the pull to the aim and W / S) that lies along the
        // craft's up goes to it and the nose keeps working toward the cursor through the roll, as
        // MouseFlight's plane does.
        s_zHold += dt;
        s_rateE += (wantE - s_rateE) * ia;
        s_rateR += (wantR - s_rateR) * ia;
        s_accX = s_accY = 0.f;
        s_turnSent[1] = s_turnSent[0], s_turnSent[0] = 0.f;
        wp = s_zPull = std::clamp(s_rateE * csh + s_rateR * ssh, -maxPitch, maxPitch);
        const float full = kRollBase * (1.f + 2.f * std::clamp(s_zHold / 0.5f, 0.f, 1.f));
        float a = std::copysign(unitsForF(kTurnCurve, std::min(std::fabs(s_rollRate) / full, 1.f) * maxTurn), s_rollRate) / 72.f;
        float b = -unitsForF(kPitchCurve, wp) / 72.f;  // (a, b: what the game's controls should get, as fractions of the stick)
        if (std::fabs(a) * 72.f < float(kMinUnits)) a = 0.f;
        if (std::fabs(b) * 72.f < float(kMinUnits)) b = 0.f;
        gateUnshape(a, b);
        ux = int(std::lround(a * 72.f)), uy = int(std::lround(b * 72.f));
        if (ux == 0 && uy == 0) ux = 1;  // (never the stick at rest: the game would start its own roll back level)
    } else {
        if (zWanted) {
            // leading in to a roll: only the motion along the craft's up is asked for, and the
            // sideways motion is taken down at kLeadInDecel
            const float wpar = wantE * csh + wantR * ssh;
            float par = s_rateE * csh + s_rateR * ssh, lat = -s_rateE * ssh + s_rateR * csh;
            par += (wpar - par) * ia;
            lat -= std::clamp(lat, -kLeadInDecel * dt, kLeadInDecel * dt);
            s_rateE = par * csh - lat * ssh, s_rateR = par * ssh + lat * csh;
        } else {
            s_rateE += (wantE - s_rateE) * ia;
            s_rateR += (wantR - s_rateR) * ia;
        }
        // the game's axes as they will be when the stick is answered, two frames on: the craft's
        // left and up turned on by its roll's rate
        const float ahead = 2.f * shownStep, ca = std::cos(ahead), sa = std::sin(ahead);
        const auto on = [&](V3 v) {
            const float a = dot(v, dFde), b = dot(v, levelRight);
            return add(mul(dFde, a * ca - b * sa), mul(levelRight, a * sa + b * ca));
        };
        const V3 leftOn = on(cr.left), upOn = on(cr.up);
        // the pull and turn rates that move the nose as asked (when the two move it nearly the same
        // way - on a knife edge upside down - the nearest they can do), for the turn's axis the game
        // uses with the stick's up / down past half (big) or not
        const auto solve = [&](bool big, float& p, float& y) {
            const ControlAxes ax = controlAxes(leftOn, upOn, F, allLocal, blendTurn, big ? 1.f : 0.f);
            const float pE = dot(ax.pull, dFde), pR = dot(ax.pull, levelRight), yE = dot(ax.right, dFde), yR = dot(ax.right, levelRight);
            const float det = pE * yR - pR * yE;
            if (std::fabs(det) > 0.15f) {
                p = (s_rateE * yR - s_rateR * yE) / det, y = (pE * s_rateR - pR * s_rateE) / det;
            } else {
                const float a = pE * pE + pR * pR + 0.0625f, b = pE * yE + pR * yR, c = yE * yE + yR * yR + 0.0625f;
                const float g1 = pE * s_rateE + pR * s_rateR, g2 = yE * s_rateE + yR * s_rateR, dd = a * c - b * b;
                p = (g1 * c - g2 * b) / dd, y = (a * g2 - b * g1) / dd;
            }
            if (s_bankWorks && (std::fabs(p) > maxPitch || std::fabs(y) > maxTurn)) {
                // More than the craft can do. Banked far over with the turn about its own up axis, the
                // turn moves the nose mostly up or down, and the two rates above lean on each other
                // (a turn of 109 deg/s left with a pull of 29 deg/s up, to go down and left): each cut
                // to its limit by itself, the pull went the wrong way and the nose hung where it was
                // (10 deg/s down for 0.8 s, asked for 58). So: the one past its limit at its limit and
                // the other anew for the nearest to what is asked.
                float best = 1e30f, bp = 0.f, by = 0.f;
                const auto consider = [&](float pp, float yy) {
                    const float e1 = s_rateE - pp * pE - yy * yE, e2 = s_rateR - pp * pR - yy * yR, err = e1 * e1 + e2 * e2;
                    if (err < best) best = err, bp = pp, by = yy;
                };
                if (std::fabs(y) > maxTurn) {
                    const float yy = std::copysign(maxTurn, y);
                    consider(std::clamp(((s_rateE - yy * yE) * pE + (s_rateR - yy * yR) * pR) / std::max(pE * pE + pR * pR, 1e-4f), -maxPitch, maxPitch), yy);
                }
                if (std::fabs(p) > maxPitch) {
                    const float pp = std::copysign(maxPitch, p);
                    consider(pp, std::clamp(((s_rateE - pp * pE) * yE + (s_rateR - pp * pR) * yR) / std::max(yE * yE + yR * yR, 1e-4f), -maxTurn, maxTurn));
                }
                p = bp, y = by;
            }
            p = std::clamp(p, -maxPitch, maxPitch), y = std::clamp(y, -maxTurn, maxTurn);
        };
        // The game changes the turn's axis with the stick's up / down past half (36 of 72 units as
        // sent), where the nose is 23 - 63 degrees up or down: the world's vertical below, the
        // craft's own up above. The axis used to be taken from the last stick sent; where the rates
        // worked out for one axis needed a stick on the other side of half, the stick went back and
        // forth every frame (38 up, 26 down, 38 up ...) and the craft shook at 30 Hz, its roll rate
        // swinging by 40 - 60 deg/s. Now the side is a state: it changes only when the rates for the
        // other side also need a stick on that other side (and not within kModeHold of the last
        // change); otherwise the stick's up / down is held at the edge of its side (below).
        const auto sentY = [&](float p, float y) {  // the stick's up / down as it would be sent, units
            float a = unitsForF(kTurnCurve, y) / 72.f, b = unitsForF(kPitchCurve, p) / 72.f;
            gateUnshape(a, b);
            return std::fabs(b) * 72.f;
        };
        const bool band = blendTurn && !allLocal && steep > 0.15f && steep < 0.8f;
        s_modeSecs += dt;
        if (!band || s_prevZ) s_bigY = std::abs(s_unitsY) > 36;  // (no difference outside the band: as last sent)
        solve(s_bigY, wp, wy);
        if (band && (sentY(wp, wy) > 36.5f) != s_bigY && s_modeSecs >= kModeHold) {
            float p2, y2;
            solve(!s_bigY, p2, y2);
            if ((sentY(p2, y2) > 36.5f) == !s_bigY) s_bigY = !s_bigY, s_modeSecs = 0.f, wp = p2, wy = y2;
        }
        // Where the bank will be when this stick is answered: the game rolls the craft 0.8 degrees
        // per degree turned toward the turn's side (1.3 while still banked the other way), and the
        // turns of the last two frames are still on their way. (Its last step carried on two frames
        // was a frame late whenever the turn was speeding up: a jump of a quarter of the turn's rate.)
        float bank = shown;  // + : banked right
        if (s_bankWorks) bank = sh;  // (the bank is given directly: no banking by the turn, only the roll as it runs)
        else
            for (int i = 1; i >= 0; i--) {
                const float r = s_turnSent[i] * kDeg;
                bank += (r * bank < 0.f ? 1.32f : 0.8f) * r * dt;
            }
        // turning against the craft's bank the game gives 0.6 + 0.2 x the stick's fraction of the
        // turn's rate, until the bank crosses level (its code; measured 2 / 3 at a third of the
        // stick, and a jump of half again when the bank crosses): ask for that much more meanwhile
        // (with a steep nose from the craft's left axis itself, as the game does: the bank off level
        // is no measure there)
        against = cr.up.y >= 0.f && (steepNose ? wy * leftOn.y < 0.f && std::fabs(leftOn.y) > 0.001f : wy * bank < 0.f && std::fabs(std::sin(bank)) > 0.001f);
        s_turnSent[1] = s_turnSent[0], s_turnSent[0] = wy;
        float fx = unitsForF(kTurnCurve, wy);
        if (against)
            for (int i = 0; i < 2; i++) fx = unitsForF(kTurnCurve, wy / (0.6f + 0.2f * std::fabs(fx) / 72.f));
        float fy = -unitsForF(kPitchCurve, wp);  // (fx, fy: the stick the game's controls should get; +x: nose right, -y: pull)
        // The game's banking also changes at half of the stick's up / down, as its controls get it
        // (after its gate correction): below, the bank goes to an angle set by left / right, slowly
        // once near it; above, it runs on at the turn's full banking rate to 60 degrees. A stick that
        // hovered at half switched the roll between about 10 and 55 deg/s each time it crossed. So
        // the side of half is kept until what is asked is clearly on the other (0.42 / 0.58), and
        // meanwhile the stick's up / down stays just on its side (at most 3 deg/s of pull off).
        if (s_bankWorks) {
            s_freeBank = std::fabs(fy) >= 36.f;  // (the game's banking is not used: nothing to keep steady)
        } else if (std::fabs(fx) >= float(kMinUnits)) {
            const float ay = std::fabs(fy) / 72.f;
            if (band && s_bigY) s_freeBank = true;  // (past half as sent is past half as taken)
            else if (!s_freeBank && ay >= 0.58f) s_freeBank = true;
            else if (s_freeBank && ay <= 0.42f) s_freeBank = false;
            if (!(band && s_bigY)) {
                if (!s_freeBank && ay > 0.47f) fy = std::copysign(0.47f * 72.f, fy);
                else if (s_freeBank && ay < 0.53f) fy = std::copysign(0.53f * 72.f, fy);
            }
        } else {
            s_freeBank = std::fabs(fy) >= 36.f;
        }
        int px = int(std::lround(fx)), py = int(std::lround(fy));
        // below the smallest stick that moves the nose, the turn owed adds up and goes out one
        // frame at a time (so slow moves stay smooth and the nose settles on the aim)
        const auto small = [&](int& u, float& owed, float want, float minRate) {
            if (std::abs(u) >= kMinUnits) {
                owed = 0.f;
                return;
            }
            u = 0;
            if (std::fabs(want) < 0.15f) {
                owed = 0.f;
                return;
            }
            owed += want * dt;
            if (std::fabs(owed) >= 0.5f * minRate * dt) u = owed > 0.f ? kMinUnits : -kMinUnits, owed -= std::copysign(minRate * dt, owed);
        };
        // (The stick never rests here: a lone frame at rest lets the game roll the craft toward
        // level for that frame and, in places, move the nose - both stuttered between the small
        // steps. With nothing to do it holds 1 unit. The roll back level is flown above.)
        {
            const bool stepX = std::abs(px) < kMinUnits, stepY = std::abs(py) < kMinUnits;
            small(px, s_accX, wy, kMinTurn);
            small(py, s_accY, -wp, kMinPitch);
            // What to send so that the game's gate correction gives that pair. A small step on one
            // axis counts too: sent beside a large stick on the other as it was, it took the pair
            // past the octagon's edge and the game read the large one as full (68 units with a 5-unit
            // step turned at 71.7 deg/s instead of 60, for that frame: a pop with every step).
            float a = (stepX ? float(px) : fx) / 72.f, b = (stepY ? float(py) : fy) / 72.f;  // what the game's controls should get
            float ga = a, gb = b;
            gateUnshape(ga, gb);
            // Rounded to whole units, but not to a neighbour of what was sent last frame for less
            // than kUnitHold of a unit: with both axes far over, one unit is up to 15% of the full
            // rate (the game's gate correction and its response are steepest there: 34 units on both
            // axes is 43% of full, 38 is all of it), and a value hovering between two units switched
            // the turn by 10 deg/s from frame to frame.
            const auto units = [&](float want, int last) {
                if (!s_prevZ && std::abs(last) >= kMinUnits && std::fabs(want - float(last)) <= kUnitHold) return last;
                return int(std::lround(want));
            };
            if (px != 0 && py != 0) {
                ux = stepX ? int(std::lround(ga * 72.f)) : units(ga * 72.f, s_unitsX);
                uy = stepY ? int(std::lround(gb * 72.f)) : units(gb * 72.f, s_unitsY);
                if (std::abs(uy) < kMinUnits) {  // (not into the range the game ignores: that axis at its smallest, the other to suit)
                    uy = b < 0.f ? -kMinUnits : kMinUnits;
                    ux = int(std::lround(gateSolve(a, float(uy) / 72.f) * 72.f));
                }
                if (std::abs(ux) < kMinUnits) {
                    ux = a < 0.f ? -kMinUnits : kMinUnits;
                    uy = int(std::lround(gateSolve(b, float(ux) / 72.f) * 72.f));
                    if (std::abs(uy) < kMinUnits) uy = b < 0.f ? -kMinUnits : kMinUnits;
                }
            } else {
                ux = px != 0 && !stepX ? units(fx, s_unitsX) : px;
                uy = py != 0 && !stepY ? units(fy, s_unitsY) : py;
            }
            // the stick's up / down on the side of half that the turn's axis was worked out for
            if (band) {
                const int lim = s_bigY ? 37 : 36;
                if (s_bigY ? std::abs(uy) < lim : std::abs(uy) > lim) {
                    uy = (uy != 0 ? uy < 0 : fy != 0.f ? fy < 0.f : s_unitsY < 0) ? -lim : lim;
                    if (ux != 0) ux = int(std::lround(gateSolve(a, float(uy) / 72.f) * 72.f));
                    if (ux == 0 && a != 0.f) ux = a < 0.f ? -kMinUnits : kMinUnits;
                }
            }
            if (ux == 0 && uy == 0) ux = 1;
            // With the nose up past 42 degrees the game flies the craft about its own axes (+0x701)
            // for as long as the stick's left / right is off its rest at all - by a single unit, which
            // turns nothing (a flight's log, nose up 44 - 80 degrees: +0x701 set in all 308 frames
            // that answered a stick of 5 units or more and in all 20 that answered 1 unit, clear in
            // all 36 that answered 0). The rates above are worked out for the craft's own axes there,
            // so the stick's left / right is not let go: with it at 0 the pull went about the level
            // axis instead for that frame. Wings level that is the same thing; banked - and here the
            // bank goes with the turn - the nose's motion jumped by 15 - 20 deg/s there and back.
            if (s_bankWorks && ux == 0 && blendTurn && steep > 0.45f) ux = 1;
        }
        // while the game does not roll the craft with Z: the stick at rest, where the game rolls it
        // level or upright by itself
        if (!s_zWorks && rollKey == 0.f && (s_resting || (upsideDown && !steepNose)) && asked0 < kRestWake) ux = uy = 0, s_accX = s_accY = 0.f;
    }
    // The bank (this branch): the craft's roll rate is given to it directly. The game's controls
    // (0x7FC32440, called for every craft each frame it flies) end by storing the craft's pitch, turn
    // and roll rates (craft +0x45C / +0x460 / +0x464, deg/s), and the craft's update that follows
    // turns the craft by them: the roll about its nose. controlsDone (below) runs right after the
    // controls and puts s_bankRate in the roll's place, unless the game sees Z held (its own roll:
    // A / D, the roll back upright, a steep dive's; a controller's).
    // Until now the craft's bank was the game's: it rolls the craft 0.8 degrees per degree turned,
    // to 60 at most, holds that bank for as long as the stick is off its rest, and levels it only
    // with the stick at rest. The roll back level had to be flown with Z (above), and the game
    // gives no turn while Z is held.
    // Now it is MouseFlight's rule (Plane.cs, RunAutopilot), which is War Thunder's look:
    // - the roll into the turn ("agressiveRoll"): sensitivity (5) x how far the point flown to lies
    //   to the craft's side, at most 1: the craft rolls until its top points at that point;
    // - the roll back level ("wingsLevelRoll"): the height of the craft's right wing's direction;
    // - the first counts by the angle from the nose to the point flown to over 10 degrees (at most
    //   1), the second by the rest. So the bank comes with the turn, and goes as the nose closes on
    //   the aim: at once, and more slowly the nearer it is. The turn goes on meanwhile.
    // The point flown to is the aim with the keys (flyE, flyR). While W / S are held nothing rolls
    // the craft level (MouseFlight: the keyboard's pitch takes the roll from the autopilot).
    // Where it differs from MouseFlight, for the game's flight model:
    // - The bank stops at kBankMax, and a point below the nose is taken as if it were as far above
    //   it (a turn down and to the right banks right, as one up and to the right does; straight down
    //   does not roll the craft). MouseFlight's plane rolls on to 90 degrees and onto its back, since
    //   it turns only by pulling. The game's craft turns about the world's vertical whatever its bank
    //   and pushes down as fast as it pulls up; on its back the game turns it the other way round.
    // - The game has bank limits of its own, in each craft's settings (+0x48 / +0x4C; -60 / 60 in
    //   the flights so far). The craft's update (its rates' limiter, 0x7FC361D4, craft vtable
    //   +0x218) drops the roll rate whole for a frame in which the bank (+0x448) would pass a limit
    //   that way, unless the game rolls the craft with Z, the craft is upside down (its up's height
    //   -0.1 or less) or its nose is steeper than its settings' +0x30. (A flight's log: banked past
    //   55 degrees with the game's banking asking for more, the bank stood still in 1143 of 1842
    //   frames; under 30 degrees it followed the roll rate at 0.98, r = 0.98.) So the bank asked
    //   for stays kBankInside inside those limits: the game never has to stop it dead.
    // - With the nose steep (kBankFlat .. kBankSteep) the rule fades out and the roll is left as it
    //   is: there is no level there. Upside down likewise (the roll back upright is flown above).
    // - The rate is MouseFlight's roll input x kBankRate, led up and down (kBankAccel, kBankDecel).
    // - The rate given is the roll about the craft's nose; the bank is against the horizon. They are
    //   not the same where the game turns the craft about its own axes (nose up past 42 degrees,
    //   above): a turn there swings the horizon round the nose, at the turn's rate x the tangent of
    //   the nose's elevation (in the model of the game's controls, a turn at 37 deg/s with the nose
    //   45 degrees up: 36 deg/s, and the bank went on to 70 degrees where 26 was asked). So how
    //   fast the bank changed the last frame beside the rate given is taken (s_bankDrift, over
    //   kBankDriftSmooth) and given back the other way.
    // (upside down with no Z roll to turn the craft back upright - a mission's first seconds - the
    // roll is left to the game, which rights the craft with the stick at rest, above)
    s_bankSet = s_bankWorks && (s_zWorks || !upsideDown);
    s_bankWant = 0.f;
    const bool bankGaveLast = s_bankGave;  // (for the log)
    {
        const float lo = cfgF(craft, 0x48), hi = cfgF(craft, 0x4C);  // (as they are, if they are a bank's limits at all)
        s_bankLo = lo <= -20.f && lo >= -90.f ? lo : -60.f, s_bankHi = hi >= 20.f && hi <= 90.f ? hi : 60.f;
        const float changed = s_prevInit ? std::remainder(shown - s_prevShown, 2.f * kPi) / dt / kDeg : 0.f;  // deg/s: the bank's rate the last frame
        const float part = std::min(1.f, dt / kBankDriftSmooth);
        // (not from a frame in which the game's own limit may have stopped the roll: that is no drift)
        const bool atLimit = s_bankGiven > 0.f ? s_prevShown / kDeg > s_bankHi - 2.f : s_prevShown / kDeg < s_bankLo + 2.f;
        if (s_bankWorks && s_bankGave && s_prevInit && F.y * F.y < kBankSteep && !atLimit)
            s_bankDrift += (std::clamp(changed - s_bankGiven, -kBankDriftMax, kBankDriftMax) - s_bankDrift) * part;
        else
            s_bankDrift -= s_bankDrift * part;
        s_bankGave = false;
    }
    if (!s_bankWorks) {
        s_bankRate = s_bankGive = 0.f, s_zTail = 0;
    } else if (s_zOn) {
        // a roll with Z: until the game sees Z (two frames on) the craft is given the rate that roll starts with
        if (!s_prevZ) s_bankRate = s_rollRate;
        s_bankGive = s_bankRate;
        s_zTail = 2;
    } else if (s_zTail > 0) {
        // Z was let go, but the game still answers the sticks sent with it: carry on from the roll as it is
        --s_zTail;
        s_bankGive = s_bankRate = std::clamp(shownStep / dt / kDeg, -kBankRate, kBankRate);
    } else {
        float input = 0.f;  // MouseFlight's roll input (+: to the right)
        const float flat = std::clamp((kBankSteep - F.y * F.y) / (kBankSteep - kBankFlat), 0.f, 1.f);
        if (!zWanted && !upsideDown) {  // (a roll with Z is being led in: the banking stops)
            const float off = s_bankGain * std::hypot(flyE, flyR);  // deg: the point flown to, off the nose
            const float share = std::max(std::clamp(off / kBankFull, 0.f, 1.f), std::fabs(s_keyPitch));
            s_bankWant = std::clamp(std::atan2(flyR, std::fabs(flyE)), std::max(-kBankMax, (s_bankLo + kBankInside) * kDeg), std::min(kBankMax, (s_bankHi - kBankInside) * kDeg));
            const float into = std::clamp(kBankSens * std::sin(std::min(off, 90.f) * kDeg) * std::sin(s_bankWant - shown), -1.f, 1.f);
            const float level = -cr.left.y;
            input = (level + (into - level) * share) * flat;
        }
        const float target = kBankRate * input;
        const bool slower = target * s_bankRate < 0.f || std::fabs(target) < std::fabs(s_bankRate);
        const float step = (slower ? kBankDecel : kBankAccel) * dt;
        s_bankRate += std::clamp(target - s_bankRate, -step, step);
        s_bankGive = s_bankRate - s_bankDrift * flat;
    }
    s_rateV = add(mul(dFde, s_rateE), mul(levelRight, s_rateR));
    s_steerU = cr.up;
    // [steer-end]
    s_prevShown = shown, s_prevLy = cr.left.y, s_prevE = eN, s_prevH = hN, s_prevInit = true;
    s_unitsX = std::clamp(ux, -72, 72), s_unitsY = std::clamp(uy, -72, 72);
    s_prevZ = s_zOn;
    s_roll = s_zOn ? (s_rollRate < 0.f ? -1.f : 1.f) : 0.f;
    if (s_logFrames)
        logf("mouseflight", "frame %.3f: nose %.3f/%.3f roll %.2f flags %u%u%u%u; off %.2f heading, %.2f up; keys %.1f up, %.1f right; want %.1f, %.1f; asked %.1f up, %.1f right -> pull %.1f, turn %.1f deg/s%s%s -> stick %d, %d | z %d roll %.1f deg/s hold %.2f lead %.2f | half %d %d | handling %.3f %.3f brake %d boost %d | roll bound %X | brake set %u%u %.3f %.3f %.3f | game rates %.4f %.4f %.4f | aim %.2f deg off the nose, taken along the shortest way by %.2f | bank %s: asked %.1f deg, %.1f deg/s, drift %.1f, given %.1f%s; the game's own %.1f | limits: pitch %.1f .. %.1f, bank %.1f .. %.1f, steep %.1f",
             dt, hN / kDeg, eN / kDeg, shown / kDeg, rd8(craft + 0x701), rd8(craft + 0x6FD), rd8(craft + 0x6FE), rd8(craft + 0x44C), eH / kDeg, eE / kDeg,
             keyE, keyR, wantE, wantR, s_rateE, s_rateR, wp, wy, against ? " (against the bank)" : "", s_rightDir != 0.f ? " (righting)" : s_resting ? " (levelling)" : s_diveOn ? " (rolling toward the aim)" : "", s_unitsX, s_unitsY, int(s_zOn),
             s_rollRate, s_zHold, s_leadIn, int(s_bigY), int(s_freeBank), rf(craft + 0x6DC), rf(craft + 0x6E0), int(k.brake), int(k.boost), rollBound, rd8(craft + 0x6FB), rd8(craft + 0x74F), cfgF(craft, 0x50), cfgF(craft, 0x54),
             cfgF(craft, 0x58), rf(craft + 0x45C), rf(craft + 0x460), rf(craft + 0x464), aimAngle / kDeg, polar, s_bankSet ? "given" : "the game's", s_bankWant / kDeg, s_bankRate,
             s_bankDrift, s_bankGiven, s_bankZ ? " (not the last frame: the game saw Z)" : bankGaveLast ? "" : " (not the last frame)", s_bankGame, cfgF(craft, 0x38), cfgF(craft, 0x3C), cfgF(craft, 0x48), cfgF(craft, 0x4C), cfgF(craft, 0x30));
    if (s_log && s_flightSecs - s_lastLog >= 0.5) {
        s_lastLog = s_flightSecs;
        logf("mouseflight", "nose %.1f/%.1f aim %.1f/%.1f off %.1f heading, %.1f up -> stick %d, %d; camera %.2f%s%s%s%s",
             headingDeg(F), pitchDeg(F), headingDeg(s_aim), pitchDeg(s_aim), eH / kDeg, eE / kDeg, s_unitsX, s_unitsY,
             smoothstep(s_blend), s_cockpit ? " (cockpit)" : "", s_look ? " (free look)" : "", rollKeyDown != 0.f ? " (roll)" : "",
             yawKey != 0.f || pitchKey != 0.f ? " (key)" : "");
    }
}

void apply(PADStatus& st) {
    std::lock_guard lk(s_mu);
    const auto now = std::chrono::steady_clock::now();
    const float dt = s_pollInit ? std::clamp(std::chrono::duration<float>(now - s_pollAt).count(), 0.f, 0.1f) : 0.f;  // s since the last poll
    s_pollAt = now, s_pollInit = true;
    if (!s_flying) return;
    if (s_stepTestOn && s_stepIndex >= 0) {  // R2_MOUSEFLIGHT_STEPTEST: the sequence alone
        const TestStep& t = kStepTest[size_t(s_stepIndex)];
        const auto raw = [](int u) { return u ? s8(u < 0 ? -(kStickDead + std::min(-u, kStickMax)) : kStickDead + std::min(u, kStickMax)) : s8(0); };
        st = PADStatus{};
        st.err = PAD_ERR_NONE;
        st.stickX = raw(t.x), st.stickY = raw(t.y);
        if (t.z) st.button |= PAD_TRIGGER_Z;
        s_sentX = st.stickX, s_sentY = st.stickY, s_sentZ = t.z;
        return;
    }
    if (st.err != PAD_ERR_NONE) {  // (port 1 always answers; the mouse alone flies)
        st = PADStatus{};
        st.err = PAD_ERR_NONE;
    }
    // (the Falcon's gun fires with R, not A: while its update runs the left mouse button is R,
    // and Shift is nothing)
    const bool gun = !s_gunOff && s_gunAge <= 5;
    if (s_left && gun) st.button |= PAD_TRIGGER_R, st.triggerRight = 255;
    else if (s_left) st.button |= PAD_BUTTON_A;
    if (s_right) st.button |= PAD_BUTTON_B;
    if (s_middle) st.button |= PAD_BUTTON_Y;
    // The throttle (see the top): Shift / Ctrl move it, and it is sent as the game's two analog
    // triggers; past its top, R's click.
    if (s_keysOn && !gun) {
        const bool up = s_keys.boost && !s_keys.brake, down = s_keys.brake && !s_keys.boost;
        if (up && s_throttle < 1.f) {
            s_throttle = std::min(1.f, s_throttle + dt / s_throttleSecs);
        } else if (up && !s_wep && !s_wepWait) {
            if ((s_wepDwell += dt) >= kWepDwell) {
                s_wep = true, s_wepSeenShut = s_wingsOpenWanted = false, s_clickTries = 0, s_wepRepeat = 0.f;
                if (s_log) logf("mouseflight", "throttle: past the top (WEP); the craft %s", !s_hasWings ? "has no wings to close" : s_wingsShut ? "has its wings closed already" : "has its wings open");
            }
        }
        if (!up || s_throttle < 1.f) s_wepDwell = 0.f;
        if (!up) s_wepWait = false;
        if (down) {
            if (s_wep) {
                s_wep = false, s_wingsOpenWanted = s_hasWings, s_clickTries = 0;
                if (s_log) logf("mouseflight", "throttle: back from past the top");
            }
            s_throttle = std::max(-1.f, s_throttle - dt / s_throttleSecs);
        }
        // R's click, a press at a time
        bool press = false;
        if (s_wep && s_hasWings) {
            if (s_wingsShut) {
                s_wepSeenShut = true;
            } else if (s_wepSeenShut) {  // (opened in the game's own way: a press of fire)
                s_wep = false, s_wepWait = true;
                if (s_log) logf("mouseflight", "throttle: the wings were opened; back at the top");
            } else {
                press = true;
            }
        } else if (s_wep) {
            press = (s_wepRepeat -= dt) <= 0.f;
        } else if (s_wingsOpenWanted) {
            if (s_hasWings && s_wingsShut) press = true;
            else if (s_clickHold <= 0.f && s_clickGap <= 0.f) s_wingsOpenWanted = false;  // (not while a click that may yet close them is out)
        }
        // the shuttle: its wings are up only with the brake or with the throttle at its bottom
        const bool bottom = s_throttle <= -1.f;
        if (s_shuttle && !down && !bottom && s_shuttleUp && s_shuttleStill) press = true;
        // (with the brake on, L's click opens closed wings in the game - and folds the shuttle's:
        // R's click, which would undo that, waits until the brake has been off for kClickGap)
        if (down) press = false, s_clickHold = 0.f, s_clickGap = kClickGap;
        if (press && s_clickHold <= 0.f && s_clickGap <= 0.f) {
            if (s_hasWings && s_clickTries >= kClickTries) {  // (the game is not taking the click now)
                if (s_log) logf("mouseflight", "throttle: R's click went out %d times and the wings are as they were; left at that", s_clickTries);
                s_wep = s_wingsOpenWanted = false, s_wepWait = true;
            } else {
                s_clickHold = kClickHold, s_wepRepeat = kWepRepeat, ++s_clickTries;
            }
        }
        if (s_clickHold > 0.f) {
            st.button |= PAD_TRIGGER_R;  // (the button alone: the game's handlers test nothing else)
            if ((s_clickHold -= dt) <= 0.f) s_clickGap = kClickGap;
        } else if (s_clickGap > 0.f) {
            s_clickGap -= dt;
        }
        const float t = s_wep ? 1.f : s_throttle;
        const auto raw = [](float part) { return u8(std::lround(kTriggerRest + std::clamp(part, 0.f, 1.f) * kTriggerTravel)); };
        if (down || (s_shuttle && bottom && !s_shuttleUp)) st.button |= PAD_TRIGGER_L, st.triggerLeft = 255;  // the brake: in full and at once, whatever the throttle (and for the shuttle at the throttle's bottom, until its wings are up)
        else if (t > 0.f) st.triggerRight = std::max(st.triggerRight, raw(t));
        else if (t < 0.f) st.triggerLeft = std::max(st.triggerLeft, raw(-t));
    }
    if (st.triggerLeft > 40 || (st.button & PAD_TRIGGER_L)) s_padBrake = true;
    if (st.triggerRight > 40 || (st.button & PAD_TRIGGER_R)) s_padBoost = true;
    if (!s_engaged) return;
    const float px = physicalFraction(st.stickX), py = physicalFraction(st.stickY);
    if (std::fabs(px) > kOverride || std::fabs(py) > kOverride) {
        s_disengage = true;  // a controller's stick flies (the next frame lets go of the aim)
        return;
    }
    if (s_roll != 0.f) {  // A / D: the game's roll (Z with the stick)
        st.button |= PAD_TRIGGER_Z;
        st.stickX = rawFor(s_unitsX);
        st.stickY = rawFor(s_unitsY);
        s_sentX = st.stickX, s_sentY = st.stickY, s_sentZ = true;
        return;
    }
    s_zPhys = st.button & PAD_TRIGGER_Z;
    if (!s_zPhys) st.stickX = rawFor(s_unitsX);  // (a controller's Z roll keeps its stick)
    st.stickY = rawFor(s_unitsY);
    s_sentX = st.stickX, s_sentY = st.stickY, s_sentZ = s_zPhys;
}

// For the overlay (gfx/menu.cpp): whether the throttle's bar is shown, how far up it is (0: the
// craft's slowest, 0.5: the game's own speed, 1: the top), whether it is past the top, and
// whether Ctrl's brake is on over it.
bool throttleBar(float& level, bool& wep, bool& brake) {
    std::lock_guard lk(s_mu);
    if (!s_flying || !s_keysOn || (!s_gunOff && s_gunAge <= 5)) return false;
    wep = s_wep;
    brake = s_keys.brake && !s_keys.boost;
    level = s_wep ? 1.f : 0.5f * (s_throttle + 1.f);
    return true;
}

// After the game's controls (0x7FC32440, hle_CraftControls) have worked out a craft's pitch, turn
// and roll rates: for the player's craft with the autopilot steering, the roll rate (craft +0x464,
// deg/s, + to the right) becomes the one for the bank (gameFrame, at "The bank"). Not while the
// game sees the roll's button held with the stick (Z: the game's own roll - A / D, the roll back
// upright, a controller's); the test is the controls' own ([input + 0xE4] & [input + 4]).
// The craft's update that follows (in the same call of the craft's frame, 0x7FC30DFC) turns the
// craft by these rates, and still zeroes them where it does.
void controlsDone(u32 craft) {
    if (!craft || craft != s_craft) return;
    s_bankAge = 0;
    s_bankGame = rf(craft + 0x464);
    s_bankZ = false;
    if (!s_bankSet) return;
    const u32 input = rd32(craft + 0x380);
    if (input >= 0x7FC00000u && input < 0x81800000u && (rd32(input + 0xE4) & rd32(input + 4)) != 0) {
        s_bankZ = true;
        return;
    }
    wf(craft + 0x464, s_bankGive);
    s_bankGiven = s_bankGive, s_bankGave = true;
}

CameraOverride::CameraOverride(u32 matrix) : m_addr(matrix) {
    if (matrix < 0x7FC00000u || matrix >= 0x81800000u || !s_craft) return;
    const Frame cam = readFrame(matrix);
    const Frame cr = readCraft(s_craft);
    const V3 rel = sub(cam.pos, cr.pos);
    if (dot(rel, rel) > kCamMaxDistance * kCamMaxDistance) return;  // (not the flight camera)
    s_gameCamF = cam.fwd, s_gameCamU = cam.up;
    s_haveGameCam = true;
    // the game camera's distance behind and height in its own axes (low-passed each game frame)
    s_rawBack = -dot(rel, cam.fwd), s_rawUp = dot(rel, cam.up), s_rawSide = dot(rel, cam.left);
    if (s_logFrames) s_probe.craftAtCam = cr.pos, s_probe.rawBack = s_rawBack, s_probe.rawUp = s_rawUp, s_probe.rawSide = dot(rel, cam.left);
    s_cockpit = s_rawBack < kCamMinBack;
    if (s_cockpit) s_offsetInit = false;  // (start over when it leaves the cockpit)
    const float w = smoothstep(s_blend);
    showBegin(s_craft, !(w <= 0.001f || s_cockpit || !s_camInit));  // (the fighter as shown, for the scene this camera films)
    if (w <= 0.001f || s_cockpit || !s_camInit) {
        s_camActive = false;
        if (s_logFrames) {
            s_probe.cam = true, s_probe.rig = false, s_probe.camF = cam.fwd;
            s_probe.back = s_rawBack, s_probe.up = s_rawUp, s_probe.side = dot(rel, cam.left);
        }
        return;
    }
    float back = s_offsetInit ? s_backF : s_rawBack, up = s_offsetInit ? s_upF : s_rawUp;
    if (s_offsetInit && s_tow > 0.f) {
        // the tow cable view: further back, at the same angle
        back = s_backF + (std::max(s_towBack, s_backF) - s_backF) * smoothstep(s_tow);
        up = s_ratio * back;
    }
    if (s_offsetInit && s_tail > 0.f) {
        // the view with an enemy on the tail: further back, no higher than kTailUp
        const float t = smoothstep(s_tail), far = std::max(s_tailBack, back);
        up += (std::min(kTailUp, s_ratio * far) - up) * t;
        back += (far - back) * t;
    }
    // the rig's camera, blended with the game's
    V3 l, u;
    V3 rigF = norm(s_camF);
    frameFor(rigF, s_camUp, l, u);
    // the bombing view: the rig looks s_bombTilt below the aim (no further down than straight down
    // less 5 degrees), the craft just above its line
    const float bomb = smoothstep(s_bomb);
    if (bomb > 0.f) {
        const float tilt = std::clamp(bomb * s_bombTilt, 0.f, std::max(0.f, std::asin(std::clamp(rigF.y, -1.f, 1.f)) + kAimMaxElev));
        const V3 f2 = add(mul(rigF, std::cos(tilt)), mul(u, -std::sin(tilt))), u2 = add(mul(rigF, std::sin(tilt)), mul(u, std::cos(tilt)));
        rigF = f2, u = u2;
    }
    const V3 rigPos = add(add(cr.pos, mul(rigF, -back)), mul(u, up + (kBombRaw * back - up) * bomb));
    const V3 f = turnToward(norm(cam.fwd), rigF, w);
    frameFor(f, norm(lerp(norm(cam.up, kUp), u, w), kUp), l, u);
    const V3 pos = lerp(cam.pos, rigPos, w);
    for (int i = 0; i < 12; i++) m_saved[i] = rd32(matrix + u32(i) * 4);
    const V3 rows[4] = {l, u, f, pos};
    s_viewL = l, s_viewU = u, s_viewF = f, s_viewPos = pos;
    for (int r = 0; r < 4; r++) {
        wf(matrix + u32(r) * 12, rows[r].x);
        wf(matrix + u32(r) * 12 + 4, rows[r].y);
        wf(matrix + u32(r) * 12 + 8, rows[r].z);
    }
    m_on = true;
    s_camActive = true;
    s_eyeRig = 3;  // (this frame's draw, the next frame's update, and one more to hand back to the game's own eye)
    if (s_logFrames) {
        const V3 r = sub(pos, cr.pos);
        s_probe.cam = true, s_probe.rig = true, s_probe.camF = f;
        s_probe.back = -dot(r, f), s_probe.up = dot(r, u), s_probe.side = dot(r, l);
    }
}

CameraOverride::~CameraOverride() {
    if (!m_on) return;
    for (int i = 0; i < 12; i++) wr32(m_addr + u32(i) * 4, m_saved[i]);
}

// The craft's place from the view's eye. Every craft keeps one at +0x3A0 (three floats), and the
// game uses it twice:
// - Each frame (0x7FC30CA8, craft vtable +0x110) it adds the craft's step (+0x3B8) less a vector the
//   camera's code gave the craft (+0x3AC) to it; if its length has come apart from the craft's
//   real distance to the eye (the squares more than 1 apart) it takes the real place instead; then
//   it puts the craft itself at the eye + that place (0x7FC31510). The eye is the view's
//   ([r13-0x5020] +0x138), as the last CameraSetup worked it out from the camera it was given.
// - The craft's draw (0x7FC350A4, vtable +0x14) draws the model at the engine camera's position
//   ([r13-0x4BA0] +0x3C) + that place, not where the craft's matrix says.
// With the game's own camera the two agree with the craft's position (the camera's code keeps the
// books). With the rig's camera the eye is the rig's, which swings round the craft with the aim,
// the keys' turns and the free look; the game's books know nothing of that. Only lengths are
// compared, so a sideways difference went through: the craft itself was moved sideways in the
// world, by up to 2.6 units in one frame (version 21's log: it would have been in 17% of the
// frames), for a few frames at a time, and its model was drawn that much off the craft again
// (the view is set up before and after the move, and the draw's eye is the later one). Those
// were the pops of the fighter's place that easing its attitude could not touch.
// So with the rig's camera: before the game's update the place is set so that the update leaves
// the craft where it is (eyeOffsetUpdate). That alone also puts the model on the craft: with
// it, version 21's log has the place the draw would use equal to the craft's real place from the
// draw's camera in every frame. The draw is given the real place all the same (DrawnCraft, put
// back after), so that it does not depend on that order of things. For every craft.
void eyeOffsetUpdate(u32 craft) {
    if (s_eyeRig <= 0 || craft < 0x7FC00000u || craft >= 0x81800000u || rd8(kNoEyeOffset) != 0) return;
    const u32 view = rd32(kViewPtr);
    if (view < 0x7FC00000u || view >= 0x81800000u) return;
    const V3 rel = sub(rv(craft + 0xA8), rv(view + 0x138));
    const V3 add1 = sub(rv(craft + 0x3B8), rv(craft + 0x3AC));  // what the game adds now
    if (s_logFrames && craft == s_craft) {
        const V3 own = add(rv(craft + 0x3A0), add1);  // the game's own place after its update
        s_probe.pulled = std::fabs(dot(rel, rel) - dot(own, own)) > 1.f ? 0.f : std::sqrt(dot(sub(own, rel), sub(own, rel)));
    }
    if (s_eyeFixOff) return;
    const V3 pre = sub(rel, add1);
    wf(craft + 0x3A0, pre.x), wf(craft + 0x3A4, pre.y), wf(craft + 0x3A8, pre.z);
}

DrawnCraft::DrawnCraft(u32 craft) {
    if (!s_camActive || craft < 0x7FC00000u || craft >= 0x81800000u) return;
    const u32 cam = rd32(kEngineCameraPtr);
    if (cam < 0x7FC00000u || cam >= 0x81800000u) return;
    const V3 real = sub(rv(craft + 0xA8), rv(cam + 0x3C));
    if (s_logFrames && craft == s_craft && !s_probe.drawn) {
        const V3 d = sub(rv(craft + 0x3A0), real);
        s_probe.drawn = true, s_probe.drawnOff = {dot(d, s_viewL), dot(d, s_viewU), dot(d, s_viewF)};
    }
    if (s_eyeFixOff) return;
    m_addr = craft + 0x3A0;
    for (int i = 0; i < 3; i++) m_saved[i] = rd32(m_addr + u32(i) * 4);
    wf(m_addr, real.x), wf(m_addr + 4, real.y), wf(m_addr + 8, real.z);
    m_on = true;
}

DrawnCraft::~DrawnCraft() {
    if (!m_on) return;
    for (int i = 0; i < 3; i++) wr32(m_addr + u32(i) * 4, m_saved[i]);
}

// The HUD (0x7FCCB418) takes the camera's matrix from the camera manager (+0x384, through
// 0x7FC1CE38): the radar globe copies it (0x7FCD4E34) and turns its compass ring by the heading of
// its forward row (0x7FCD21D0, 0x7FCDD118). That is the game's own camera, which follows the
// craft, so with the rig's camera the compass stayed with the craft. For the HUD's draw it gets
// the camera the view was given.
HudCamera::HudCamera() {
    showEnd();  // (the scene is drawn: the craft's own matrix back)
    if (!s_camActive || !s_craft) return;
    const u32 mgr = rd32(kCameraManagerPtr);
    if (mgr < 0x7FC00000u || mgr >= 0x81800000u) return;
    m_addr = mgr + 0x384;
    const Frame cam = readFrame(m_addr);
    const bool same = dot(norm(cam.fwd), norm(s_gameCamF)) > 0.9995f;  // (the flight camera's, as CameraSetup was given)
    static int noted = -1;
    if (s_log && noted != int(same)) {
        noted = int(same);
        logf("mouseflight", "hud camera: the HUD's camera matrix at %08X %s", m_addr, same ? "is the flight camera's: given the rig's for the HUD" : "is not the flight camera's: left alone");
    }
    if (!same) return;
    for (int i = 0; i < 12; i++) m_saved[i] = rd32(m_addr + u32(i) * 4);
    const V3 rows[4] = {s_viewL, s_viewU, s_viewF, s_viewPos};
    for (int r = 0; r < 4; r++) {
        wf(m_addr + u32(r) * 12, rows[r].x);
        wf(m_addr + u32(r) * 12 + 4, rows[r].y);
        wf(m_addr + u32(r) * 12 + 8, rows[r].z);
    }
    m_on = true;
}

HudCamera::~HudCamera() {
    if (!m_on) return;
    for (int i = 0; i < 12; i++) wr32(m_addr + u32(i) * 4, m_saved[i]);
}

// The Falcon's gun. In the level Death Star Escape the player aims the Falcon's gun; the craft
// itself flies on its own (the game's controls do not run for it). The gun is the cockpit object
// PLAYERcockpitFalconGun (vtable 0x7FDC1B84), and its update (0x7FC53364, vtable +0x64;
// hle_FalconGunUpdate) reads the stick and turns the gun:
// - the stick's two axes come from the cockpit's input ([cockpit + 0xF4]; the floats at input + 8
//   + 4 x the ids at input + 0x110 for left / right and + 0x10C for up / down), the up / down one
//   negated; both are shaped for the stick's gate, then by a response curve each (0x7FC68038 with
//   the curves' kinds at cockpit +0x1D0 / +0x1D4), cut off at +0x310 / +0x314 of the stick's way.
//   The C stick is added in the same way for the rest of the way, and the sum is halved;
// - the aim asked for is that x a range: yaw = -(left / right) x [+0x2F8], pitch = -(up / down) x
//   |[+0x2FC]| (or |[+0x300]| for the other side), in degrees. So the stick's place is the gun's
//   aim: the stick held half over holds the gun half way to the edge of what it can reach. (The
//   numbers in a flight's log: yaw 128.92, pitch -69.71 / 50.50 - the pitch's two are its lowest
//   and highest, taken without their signs - and the stick's cut-offs 0.35 / 0.55. So the gun
//   reaches 64 degrees to each side, 35 down and 25 up, a third of that with the main stick
//   alone. Version 32 took a range below 1 for not being one, the -69.71 with it, and did nothing
//   at all: the gun stood still.)
// - if that is 0.2 degrees or more from where the gun is (+0x1E0 pitch, +0x1E4 yaw), the gun
//   turns toward it at that distance x [+0x308] deg/s, at least 2 (the turning itself is at
//   cockpit +0x1EC, by 0x7FC0A3C4).
// The autopilot knew none of this. It took the craft's nose, which never moves there, for what it
// steers, and asked for a turn rate by how far the mouse's aim was off it: 5 degrees of the mouse
// was most of the stick's way and 10 all of it, so the gun went to the edge of what it can reach
// (a flight's log: the stick at 35 - 68 units for an aim 2 - 8 degrees off the nose).
// Now, for as long as that update runs with the autopilot engaged, the mouse aims the gun itself:
// its moves turn an aim kept in the gun's own angles (by the same angle as the mouse turns the aim
// in flight), held inside what the gun can reach (half of each range, as with both sticks hard
// over). For one call of the update the two axes read as hard over (left / right +1; up / down +1
// or -1 by the side the aim is on; there the gate and every curve give exactly the cut-off
// values), the yaw's range and that side's pitch range are set so that this is the aim wanted,
// and [+0x308] so that the gun goes kGunFollow of the way there in this frame (the game's
// own value takes the gun a good part of a second: right for a stick, slow for a mouse). An aim
// nearer than the game's 0.2 degrees is asked for 0.21 degrees off, with [+0x308] so that the gun
// turns only as far as meant. Everything is put back when the call is over.
// R2_MOUSEFLIGHT_NO_GUN=1 leaves the gun to the stick.
GunAim::GunAim(u32 cockpit) {
    if (cockpit < 0x7FC00000u || cockpit >= 0x81800000u) return;
    s_gunAge = 0;
    const float pitch = rf(cockpit + 0x1E0), yaw = rf(cockpit + 0x1E4);
    const float rangeYaw = rf(cockpit + 0x2F8), rangeDown = rf(cockpit + 0x2FC), rangeUp = rf(cockpit + 0x300), gain = rf(cockpit + 0x308);
    const float cutX = rf(cockpit + 0x310), cutY = rf(cockpit + 0x314);
    const u32 input = rd32(cockpit + 0xF4);
    const bool inputOk = input >= 0x7FC00000u && input < 0x81800000u;
    const u32 idX = inputOk ? rd32(input + 0x110) : 0xFFFFu, idY = inputOk ? rd32(input + 0x10C) : 0xFFFFu;
    if (s_log && s_gunLogged != cockpit) {
        s_gunLogged = cockpit;
        logf("mouseflight", "the Falcon's gun (cockpit %08X): at pitch %.2f yaw %.2f; ranges yaw %.2f, pitch %.2f / %.2f, second %.2f; turn gains %.3f %.3f; the stick's cut-offs %.3f %.3f;"
                            " curves %u %u %u %u; input %08X, axes %u %u (now %.3f %.3f); the turning's mode %u, rate %.4f",
             cockpit, pitch, yaw, rangeYaw, rangeDown, rangeUp, rf(cockpit + 0x304), gain, rf(cockpit + 0x30C), cutX, cutY, rd32(cockpit + 0x1D0), rd32(cockpit + 0x1D4), rd32(cockpit + 0x1D8),
             rd32(cockpit + 0x1DC), input, idX, idY, inputOk && idX < 0x100u ? rf(input + 8 + idX * 4) : 0.f, inputOk && idY < 0x100u ? rf(input + 8 + idY * 4) : 0.f, rd8(cockpit + 0x1EC + 0x74),
             rf(cockpit + 0x1EC + 0x78));
    }
    s_gunCurPitch = pitch, s_gunCurYaw = yaw;
    if (!s_gunOn || !s_engaged || !s_flying) {
        s_gunInit = false;
        return;
    }
    // (only with numbers that are what the game's code makes of them)
    const auto within = [](float v, float lo, float hi) { return v >= lo && v <= hi; };
    const float reachYaw = 0.5f * std::fabs(rangeYaw), reachDown = 0.5f * std::fabs(rangeDown), reachUp = 0.5f * std::fabs(rangeUp);
    if (!inputOk || idX >= 0x100u || idY >= 0x100u || !within(reachYaw, 0.5f, 180.f) || !within(reachDown, 0.5f, 180.f) || !within(reachUp, 0.5f, 180.f) || !within(gain, 0.01f, 1000.f) ||
        !within(cutX, 0.05f, 1.f) || !within(cutY, 0.05f, 1.f) || !within(pitch, -180.f, 180.f) || !within(yaw, -180.f, 180.f)) {
        if (s_log && !s_gunRefused) logf("mouseflight", "the Falcon's gun: its numbers are not what the game's code makes of them; the mouse does not aim it");
        s_gunRefused = true, s_gunMovePitch = s_gunMoveYaw = 0.f;
        return;
    }
    s_gunRefused = false;
    if (!s_gunInit) s_gunPitch = s_gunEasePitch = pitch, s_gunYaw = s_gunEaseYaw = yaw, s_gunInit = true;
    s_gunPitch = std::clamp(s_gunPitch + s_gunMovePitch, -reachDown, reachUp);
    s_gunYaw = std::clamp(s_gunYaw + s_gunMoveYaw, -reachYaw, reachYaw);
    s_gunMovePitch = s_gunMoveYaw = 0.f;
    // the eased aim: toward the mouse's, kGunEase behind it
    const float dt = std::clamp(s_gunDt, 1.f / 240.f, 0.1f);
    const float ease = 1.f - std::exp(-dt / kGunEase);
    s_gunEasePitch += (s_gunPitch - s_gunEasePitch) * ease, s_gunEaseYaw += (s_gunYaw - s_gunEaseYaw) * ease;
    // the aim to ask for this frame, and how fast the gun is to turn to it
    float askPitch = s_gunEasePitch, askYaw = s_gunEaseYaw, turn = gain;
    const float off = std::hypot(askPitch - pitch, askYaw - yaw);
    if (off >= kGunFine) {
        turn = std::max(gain, kGunFollow / dt);
    } else if (off >= kGunLeast) {
        askPitch = pitch + (askPitch - pitch) * (kGunFine / off), askYaw = yaw + (askYaw - yaw) * (kGunFine / off);
        turn = off / (kGunFine * dt);
    } else {
        askPitch = pitch, askYaw = yaw;  // (too small a move for the game's slowest turn: next frame)
    }
    const float partYaw = 0.5f * cutX, partPitch = 0.5f * cutY;  // what the two axes hard over come to
    m_obj = cockpit, m_axisX = input + 8 + idX * 4, m_axisY = input + 8 + idY * 4;
    m_saved[0] = rd32(m_axisX), m_saved[1] = rd32(m_axisY), m_saved[2] = rd32(cockpit + 0x2F8), m_saved[3] = rd32(cockpit + 0x2FC), m_saved[4] = rd32(cockpit + 0x300);
    m_saved[5] = rd32(cockpit + 0x308);
    // yaw = -(+1 x partYaw) x [+0x2F8]. Pitch: the up / down axis is negated first; a part above 0
    // goes with |[+0x2FC]| and gives a pitch below 0 (down), one below 0 goes with |[+0x300]| and
    // gives a pitch above 0 (up).
    wf(m_axisX, 1.f);
    wf(cockpit + 0x2F8, -askYaw / partYaw);
    if (askPitch >= 0.f) {
        wf(m_axisY, 1.f);
        wf(cockpit + 0x300, askPitch / partPitch);
    } else {
        wf(m_axisY, -1.f);
        wf(cockpit + 0x2FC, -askPitch / partPitch);
    }
    wf(cockpit + 0x308, turn);
    m_on = true;
}

GunAim::~GunAim() {
    if (!m_on) return;
    wr32(m_axisX, m_saved[0]);
    wr32(m_axisY, m_saved[1]);
    wr32(m_obj + 0x2F8, m_saved[2]);
    wr32(m_obj + 0x2FC, m_saved[3]);
    wr32(m_obj + 0x300, m_saved[4]);
    wr32(m_obj + 0x308, m_saved[5]);
}

void reticleBegin(u32 reticle) {
    s_reticleAge = 0;
    // (the nose's markers from the craft's own matrix; the shown one again after, if the scene is
    // still being drawn)
    s_showPaused = s_showOn;
    showEnd();
    s_reticle = reticle;
    s_ringDrawn = false;
    s_ringValid = false;
    s_noseHidden = false;
    bool engaged;
    {
        std::lock_guard lk(s_mu);
        engaged = s_engaged && s_flying;
    }
    if (!engaged || !s_craft) return;
    const Frame cr = readCraft(s_craft);
    // the outer ring: the aim 70 units out, always on the screen (at its edge when off it)
    s_ringValid = edgePoint(add(cr.pos, mul(s_aim, kRingDistance)), s_ringX, s_ringY);
    // the nose's markers (the small ring at 320 units, the side lines either side of the 70-unit
    // point, spaced by the two points' distance on the screen): with the camera looking away from
    // the nose those points come near or behind it, the game's projection runs off to thousands of
    // screen widths and flips sides, and the side lines flash across the screen - hidden then, as
    // MouseFlight hides its boresight marker behind the camera
    float x1, y1, x2, y2;
    const bool p1 = project(add(cr.pos, mul(norm(cr.fwd), kRingDistance)), x1, y1);
    const bool p2 = project(add(cr.pos, mul(norm(cr.fwd), 320.f)), x2, y2);
    s_noseHidden = !p1 || !p2 || std::fabs(x1) > 1.3f || std::fabs(y1) > 1.3f || std::fabs(x2) > 1.3f || std::fabs(y2) > 1.3f;
}

Sprite reticleSprite(u32 obj, float& x, float& y) {
    if (!s_reticle) return Sprite::Keep;
    if (obj == s_reticle + 0x38 || obj == s_reticle + 0x64 || obj == s_reticle + 0x90)
        return s_noseHidden ? Sprite::Hide : Sprite::Keep;  // (the small ring, the side lines)
    if (obj != s_reticle + 0x0C) return Sprite::Keep;
    s_ringDrawn = true;
    // once (and with R2_MOUSEFLIGHT_LOG every 2 s): the nose point worked out here against the
    // game's own, to check the craft's matrix and the view are read right
    static int checks = 0;
    static double lastCheck = -10.0;
    if (s_craft && (checks == 0 || (s_log && s_flightSecs - lastCheck >= 2.0))) {
        checks++;
        lastCheck = s_flightSecs;
        const Frame cr = readCraft(s_craft);
        float nx, ny;
        if (project(add(cr.pos, mul(cr.fwd, kRingDistance)), nx, ny))
            logf("mouseflight", "reticle: the game's outer ring at %.3f, %.3f, worked out here %.3f, %.3f%s", x, y, nx, ny,
                 std::fabs(nx - x) + std::fabs(ny - y) < 0.02f ? " (match)" : " (MISMATCH)");
        else
            logf("mouseflight", "reticle: the game's outer ring at %.3f, %.3f, the nose point did not project", x, y);
    }
    if (s_logFrames) {
        s_probe.ring = true, s_probe.noseX = x, s_probe.noseY = y;
        s_probe.ringX = s_ringValid ? s_ringX : x, s_probe.ringY = s_ringValid ? s_ringY : y;
        if (s_craft) {  // the fighter itself: its position on the screen, and whether it moved since the camera was set
            const Frame cr = readCraft(s_craft);
            s_probe.fig = project(cr.pos, s_probe.figX, s_probe.figY);
            const V3 d = sub(cr.pos, s_probe.craftAtCam);
            s_probe.figMoved = std::sqrt(dot(d, d));
        }
    }
    if (!s_ringValid) return s_noseHidden ? Sprite::Hide : Sprite::Keep;
    x = s_ringX, y = s_ringY;
    return Sprite::Move;
}

void reticleEnd() {
    if (s_showPaused && s_showInit && !s_showOn) {
        for (int i = 0; i < 9; i++) s_showTrue[i] = rd32(s_showCraft + 0x84 + u32(i) * 4);
        showWrite(s_show2);
    }
    s_showPaused = false;
    static bool noted = false;
    if (s_ringValid && !s_ringDrawn && !noted) {
        noted = true;
        logf("mouseflight", "reticle: the game drew no outer ring this frame (a view without it)");
    }
    s_reticle = 0;
}

void cameraProbe(u32 view, u32 matrix, u32 lr) {
    if (!s_log || !s_craft || matrix < 0x7FC00000u || matrix >= 0x81800000u) return;
    struct Seen {
        u32 view, lr;
        double at;
    };
    static std::vector<Seen> seen;
    Seen* e = nullptr;
    for (Seen& x : seen)
        if (x.view == view && x.lr == lr) e = &x;
    if (e && s_flightSecs - e->at < 3.0) return;
    if (!e) {
        if (seen.size() >= 32) return;
        seen.push_back({view, lr, s_flightSecs});
    } else {
        e->at = s_flightSecs;
    }
    const Frame cam = readFrame(matrix);
    const Frame cr = readCraft(s_craft);
    const V3 rel = sub(cam.pos, cr.pos);
    logf("mouseflight", "camera setup: view %08X from %08X: game camera %.1f behind, %.1f up, %.1f left of the craft, looking %.3f %.3f %.3f%s",
         view, lr, -dot(rel, cam.fwd), dot(rel, cam.up), dot(rel, cam.left), cam.fwd.x, cam.fwd.y, cam.fwd.z,
         s_camActive ? " (the rig's camera replaces it)" : "");
}

}  // namespace rt::mouseflight
