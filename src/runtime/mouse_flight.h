// Mouse flight (mouse_flight.cpp): War Thunder-style mouse aim in flight, after Brian Hernandez's
// MouseFlight (github.com/brihernandez/MouseFlight, MIT). The mouse moves an aim direction in the
// world (about the camera's axes, any attitude), not the craft; an autopilot turns the craft
// toward it through the control stick; the
// flight reticle's outer ring (hud_cross_l) is drawn where the mouse aims, its small ring and side
// lines stay on the nose; the camera follows the aim. The pointer is locked and hidden in flight
// and shown in the menus. Settings: mouseFlight / mouseFlightSpeed / mouseFlightResponse /
// mouseFlightInvertY / mouseFlightCamera / mouseFlightKeys (Controls page).
#pragma once

#include "runtime.h"

struct PADStatus;

namespace rt::mouseflight {

// what the game is showing (hle_game.cpp, each game frame; the same test as Discord's)
enum class Phase : int { None = 0, FrontEnd, Paused, Cutscene, Flying };
void setPhase(Phase p);

// input.cpp's pointer layer: the mouse while it is locked (motion in pixels), its buttons
void pointerMotion(float dx, float dy);
void pointerButton(int sdlButton, bool down);
// the pointer layer's mode: locked and hidden while the craft flies with mouse flight on, shown
// in the game's menus and on the pause screen, else hidden after 2 s without mouse input
enum class Pointer : int { AutoHide = 0, Visible, Relative };
Pointer pointerWanted();

// input.cpp's key layer (above the game's bindings): a War Thunder key in flight - true takes the
// press from the game; releases always pass. keysCancelled: the keyboard's held state dropped.
bool keyEvent(int sdlScancode, bool pressed);
void keysCancelled();

// each game frame (hle_GameFrameDelta, with the game's step for this frame): the aim follows the
// mouse and keys, the autopilot works out the stick for the next polls (craft 0: not flying)
void gameFrame(u32 craft, double gameDt);
// once per retrace from input::poll, after gyro::apply: port 1's main stick and buttons
void apply(PADStatus& port1);
// The throttle's bar (Shift / Ctrl), for the overlay: false while it is not shown; level 0 (the
// craft's slowest) .. 0.5 (the game's own speed) .. 1 (the top); wep: past the top; brake: Ctrl's
// brake is on, whatever the throttle.
bool throttleBar(float& level, bool& wep, bool& brake);

// the flight reticle (hle_game.cpp hle_ReticleDraw / hle_HudSpriteDraw)
void reticleBegin(u32 reticle);  // before the game draws it
// a sprite the game draws while the reticle is being drawn (r3 = the texture object, f1 / f2 its
// place in the reticle's -1..1 screen units): Move (the place changed) for the outer ring while
// the mouse aims, Hide for the nose's markers when their points are behind the camera or far out
// of view (the game's projection runs wild there), else Keep
enum class Sprite : int { Keep = 0, Move, Hide };
Sprite reticleSprite(u32 textureObject, float& x, float& y);
void reticleEnd();

// The camera rig (MouseFlight's): for one CameraSetup call (hle_CameraSetup), the game camera's
// matrix (rows left, up, forward, position) is replaced with one looking along the rig's
// direction from the game camera's offset behind the craft, and put back when it goes out of
// scope, so the game's own camera keeps running. Not in the cockpit view, nor unless mouse flight
// is engaged with "Camera follows the aim" on.
class CameraOverride {
public:
    explicit CameraOverride(u32 matrix);
    ~CameraOverride();
    CameraOverride(const CameraOverride&) = delete;
    CameraOverride& operator=(const CameraOverride&) = delete;

private:
    u32 m_addr = 0;
    u32 m_saved[12] = {};
    bool m_on = false;
};

// After the game's controls have worked out a craft's turn rates (hle_CraftControls): the player's
// craft is given the roll rate for its bank while the autopilot steers (mouse_flight.cpp, at
// controlsDone and "The bank").
void controlsDone(u32 craft);

// The crafts' places from the view's eye (mouse_flight.cpp, at eyeOffsetUpdate). With the rig's
// camera: before the game's update of a craft's place (hle_CraftEyeOffset) it is set so that the
// update leaves the craft where it is; for a craft's draw (hle_CraftDraw) it is the craft's real
// place from the camera, put back when the object goes out of scope.
void eyeOffsetUpdate(u32 craft);
class DrawnCraft {
public:
    explicit DrawnCraft(u32 craft);
    ~DrawnCraft();
    DrawnCraft(const DrawnCraft&) = delete;
    DrawnCraft& operator=(const DrawnCraft&) = delete;

private:
    u32 m_addr = 0;
    u32 m_saved[3] = {};
    bool m_on = false;
};

// The HUD's own copy of the camera (the radar globe and its compass ring turn by it): for the
// HUD's draw (hle_HudDraw) the camera the view was given, put back when it goes out of scope.
class HudCamera {
public:
    HudCamera();
    ~HudCamera();
    HudCamera(const HudCamera&) = delete;
    HudCamera& operator=(const HudCamera&) = delete;

private:
    u32 m_addr = 0;
    u32 m_saved[12] = {};
    bool m_on = false;
};

// The Falcon's gun (the level Death Star Escape): for one call of the gun cockpit's update
// (hle_FalconGunUpdate) the mouse's aim is what that update makes of the stick, put back when the
// object goes out of scope (mouse_flight.cpp, at GunAim).
class GunAim {
public:
    explicit GunAim(u32 cockpit);
    ~GunAim();
    GunAim(const GunAim&) = delete;
    GunAim& operator=(const GunAim&) = delete;

private:
    u32 m_obj = 0, m_axisX = 0, m_axisY = 0;
    u32 m_saved[6] = {};
    bool m_on = false;
};

// R2_MOUSEFLIGHT_LOG: CameraSetup's calls in flight (the view, its caller, the matrix it is given)
// against the craft's position, to find the flight camera for a camera that follows the aim
void cameraProbe(u32 view, u32 matrix, u32 lr);

}  // namespace rt::mouseflight
