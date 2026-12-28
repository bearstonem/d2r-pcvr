// skeletons.h - what vrcam hands the skeleton hook (skeletons.cpp) every 10 ms.
#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include "d2r_vr_build.h"
#include "upper_body_pose.h"
#ifdef D2RVR_NATIVE_OPENXR
#include "../steamvr/corpse_beam.h"
#include "../steamvr/crossbow_pose.h"
#include "../steamvr/held_collision.h"
#include "../steamvr/held_world.h"
#include "../steamvr/shield_guard.h"
#endif

namespace skel {

struct Input {
    int mode = 0;               // arms: 0 game animation, 1 test pose (arms ahead), 2 controllers
    int bodyTurn = 0;           // 0 the game's facing, 1 above the pelvis, 2 whole body faces where the camera looks
    bool hideHead = false;      // hide the hero's head from the eyes (first person): shrink it away, unless headShadow keeps it
    bool headShadow = false;    // [arms] head_shadow in full body: keep the head whole for its shadow, the eye views cut it (steamvr/head_shadow.h)
    bool lockUpper = false;     // nothing above the pelvis follows the game's animation: bind pose, then ours
    bool legsUnder = false;     // with lockUpper: pelvis and legs kept under that body - no lunge ahead, no hip turn
    bool wrist = false;         // mode 2: the hands turn with the controllers, not only follow the forearm
    bool forearmTwist = false;  // the forearm takes a share of the wrist's twist about its own axis (sleeves, bracers)
    float shieldGripCm = 0.0f;  // VR Settings > Gameplay > Shield > Shield along forearm: the shield moved up the forearm toward the elbow, so the hand reaches its grip
    float shieldOutCm = 0.0f, shieldUpCm = 0.0f;  // and out from the arm, and toward the thumb (cm, scaled by the model's forearm)
    float shieldFollowPct = 100.0f;  // VR Settings > Gameplay > Shield > Shield wrist turn: 0 strapped to the forearm, 100 turns with the wrist
    float shieldRollDeg = 0.0f;      // VR Settings > Gameplay > Shield > Shield roll: the shield turned about the forearm, + toward the little finger
    bool shieldTrace = false;   // [debug] shield_trace: log the held shield's pose chain (5 Hz, and at once on a jump)
    float wristDeg[3] = {};     // pitch, yaw, roll on top, in the controller's own axes (mirrored for the left)
    float scale = 1.0f;         // arm reach on top of the hero/user height ratio
    float userHeadM = 1.7f;     // the user's head above the floor
    float armSpanM = 0;        // calibrated grip-to-grip T-pose span; zero keeps authored proportions
    bool armStretch = true;     // [arms] stretch: an arm too short for its controller is drawn longer (vr/hand_reach.h)
    float handAlongM = 0;       // [arms] hand_along: the hand moved along itself on its controller, + toward the fingers (m)
    // Druid shapeshift form the player is in (framevr::shapeshift: 1 Werewolf, 2 Werebear,
    // from states 139/140), and [shapeshift] wolf_height / bear_height as fractions.
    int shapeForm = 0;
    float formHeight[2] = {1.0f, 1.0f};
    bool firstPerson = false;   // the player's own view (not third person, top view or a flat menu): a form is grafted
    uint32_t handsValid = 0;    // bit 0 right, bit 1 left
    uint32_t poseStamp = 0;     // input stamp that produced this pose (native XR)
    uint32_t worldEpoch = 0;    // snap-turn/recenter generation for that world placement
    bool havePoseStamp = false;
    float hand[2][3] = {};      // [0] right, [1] left: metres from the head, x right y up z back
    float rot[2][4] = {};       // controller orientation in that frame, x y z w
    float handOffset[3] = {};   // added to both hands, metres in the same frame (x right, y up, z back)
    bool haveEye = false;       // eyeModel is known: hands hang off the camera, not the hero's head bone
    float eyeModel[3] = {};     // the camera's eye point in the hero's model space
    bool followTrackedNeck = false; // native 6DoF requested; skeleton hook gates on its current world frame
    float headPitch = 0, headRoll = 0; // radians, same sample as the hands
    bool haveYaw = false;       // yawInModel is known (the hero's model matrix is found)
    float yawInModel = 0.0f;    // where the camera looks, as a yaw in model space (0 = model forward)
    bool followJump = true;     // the held upper body (and HeroEye's lift) goes up with the hips
    float jumpFrom = 0.3f;      // model units of hip rise taken for the stride's bob, not a jump
    float grip[2] = {-1.0f, -1.0f};   // the controllers' grips 0..1 ([0] right); < 0 unknown (an older bridge): the left stays on a staff
#if D2RVR_FIRST_PERSON
    bool staff = false;         // mode 2, a staff in hand: it is turned to run through the other hand too
    int staffHand = 1;          // the hand it is attached to: 0 right, 1 left
    float staffOffset[3] = {};  // cm: where the staff runs past the other hand, along that hand's own axes
    bool staffHands = true;     // both hands turn with the staff (as the game's animation grips it), not with the controllers
    // [hands] staff_free_left: the right hand holds the staff fast (no turning
    // it through the other hand); the left is free, and its grip puts it on the
    // staff, sliding along it with the controller.
    bool staffFreeLeft = false;
    // Both grips cast a spell's motion (the transport, spell_motion.h): the left grip takes the staff
    // only alone (crossbow::SoloSupportLatched).
    bool soloStaffGrip = false;
    // [hands] fist: a hand holding nothing closes into a fist with its grip
    // and relaxes when it is let go. handFree: holds nothing (vrcam's word,
    // from the game's hand slots); the left on a staff is not free.
    bool fist = false;
    bool handFree[2] = {};
    // [fist] <class>_close / <class>_open, % / 100: how far a free hand closes with the grip
    // squeezed and with it let go, per hero class (kHeroClasses) - the rigs differ: the full
    // fist rolled the paladin's fingers into his palm (2026-10-06).
    float fistClose[8] = {1.0f, 1.0f, 1.0f, 0.65f, 1.0f, 1.0f, 1.0f, 1.0f};
    float fistOpen[8] = {0.2f, 0.2f, 0.2f, 0.2f, 0.2f, 0.2f, 0.2f, 0.2f};
    float staffGrabM = 0.15f;   // the grip takes the staff only with the left hand this close to it (metres)
    float leftStaffAtM = -1.0f;      // >= 0: the left hand takes the shaft at this one place, metres ahead of the right fist (a crossbow); < 0 slides
    float leftStaffRollDeg = 0.0f;   // the left hand on the shaft turned about it (a crossbow's: from below, palm up)
    float leftStaffOffset[3] = {};   // cm: the left hand on the staff moved along its own axes, until the fist closes round the shaft
    float leftStaffTurnDeg[3] = {};  // deg: and turned about its own x, y, z, round its point on the shaft ([hands] left_hold_pitch/yaw/roll)
    // A two-handed sword ([hands] sword_two_hands): the left hand takes the hilt
    // leftHiltAtM from the right fist (toward where the game's grip has the left
    // hand; < 0 the other way) and slides at most leftHiltSlideM either side of
    // it. It only holds: the sword points where the right hand does.
    bool leftHilt = false;
    float leftHiltAtM = 0.1f;
    float leftHiltSlideM = 0.04f;
    // The bone axis the shaft or hilt runs along, from the right fist toward where the left
    // hand takes it, +-1..3 (x y z); 0 = the one nearest the palms in the game's grip. The
    // game's two-handed sword animation keeps the left hand off the hilt: that gave its X,
    // across the blade (2026-10-06); the hilt is its -Y.
    int shaftAxis = 0;
    // The wrist the game hangs it on is read from its attach bones when the grip
    // is taken (the empty one is shrunk), staffHand when they do not tell.
    bool staffHandAuto = false;
    float lineTurnDeg[3] = {34.0f, 15.0f, 0.0f};   // gunStock: the shot line alone (the bolt, the left hand) turned - pitch, yaw, roll about the controller's right, top, forward ([hands] xbow_line_*)
    bool gunFrame = true;       // gunStock: laid in the right controller's frame (GunFrame); false = the game's grip, like the staff ([hands] xbow_gun_frame)
    int stockAxis = 0;          // gunStock: the crossbow's stock as its bone's axis, +-1..3 (x y z); 0 = from the game's grip ([hands] xbow_stock_axis)
    bool gunStock = false;      // a crossbow held as the staff: its stock along the right controller, like a gun
    // A two-handed weapon in both hands (not a bow or crossbow): the game moves it from one
    // wrist's attach bone to the other's in some animations (a great axe went to the left hand
    // while walking, 2026-10-06) - both attach bones are put where the holding hand has it.
    bool bothAttach = false;
    int carryAxis = 2;
    float carryM = 0.4f;   // [hands] carry_cm / 100   // [hands] carry_axis: the other attach bone goes 40 cm along this axis of the holding one (+-1..3)
    int weaponSide = 0;         // the hand slot the weapon is in (0 right, 1 left), for [debug] bone_axes
    int weaponType = 0;         // D2RVR_WeaponType in hand (d2r_vr_state.h); a new one takes a new grip
    bool holdGrip = false;      // mode 2: the weapon keeps one grip, not the animation's (vrcam: every weapon, 2026-10-05)
    bool attacking = false;     // a skill button is down: no grip is taken from the animation then
    float weaponAdj[6] = {};
    bool leftShield=false;
    bool leftNoWeapon=false;    // the off hand holds something that is no weapon (a Warlock's grimoire): left where the game has it
    // Left-handed play (steamvr/hand_role.h, #307), mode 2 and a mirrored weapon kind only: the item on
    // R_weapon_attach (the main weapon) is held by the LEFT hand, the item on L_weapon_attach (a second
    // weapon) and the shield by the RIGHT arm. The arms themselves stay on their own controllers.
    bool leftHanded=false;
    int leftHandedTurnAxis=0;     // [hands] left_handed_turn_axis: 0 the flat's axis (hand_swap_pose.h), 1..3 the bone's x y z
    int leftHandedShieldTurn=0;   // [hands] left_handed_shield_turn: 0 along the arm, 1 out, 2 up (shield_pose.h PlaceAcross)
    // Phase 3, with leftHanded: a bow, a crossbow, a staff, a spear, a polearm or two hands on one weapon.
    // Those are posed in the mirror world (hand_swap_pose.h): the bow in the right hand and its string in
    // the left, the stock or the shaft in the left hand and the right hand supporting it.
    bool leftHandedMirror=false;
    int leftHandedItemTurn=0;     // [hands] left_handed_bow_turn_axis / _crossbow_ / _staff_ for the kind held: 0 the item's symmetry axis, 1..3 the bone's x y z
    const char* leftHandedKind="";   // that kind's name, for the log (a string that outlives the pose)
    char shrinkBone[48] = {};   // [debug] shrink_bone: the hero's bone of this name drawn shrunk to a point - what hangs on it vanishes    // mode 2: the weapon in the hand moved x y z (cm) and turned pitch yaw roll (deg), its own axes
#endif
#ifdef D2RVR_NATIVE_OPENXR
    // Held items collide (steamvr/held_collision.h; VR Settings > Combat > Weapons collide): the pair the hands hold
    // and why it may not act now (vrcam), and this pose's pushes - each drawn hand moved off its controller, metres
    // in the hands' frame, [0] right (skeletons.cpp HeldCollide, once per pose stamp; ControllerPoint adds them).
    framevr::held::Gate held{};
    // Held items meet the world (steamvr/held_world.h; VR Settings > Physics > Weapons hit walls): what each hand holds
    // that stops at walls, closed doors and the floor, and why not now (vrcam); the skeleton hook adds what it cannot
    // pose and folds the world's pushes into heldPush.
    framevr::held::Reach heldWorld{};
    float heldPush[2][3] = {};
    // A flail's chain swings (steamvr/flail_chain.h; [hands] flail_chain): a flail in a hand, first person with the
    // arms on the controllers, the setting on. Off, the game's own animation moves the chain.
    bool flailChain = false;
#endif
};

// The hero classes as the game's model folders name them (data/hd/character/player/<name>/).
inline const char* const kHeroClasses[8] = {"amazon", "sorceress", "necromancer", "paladin", "barbarian", "druid", "assassin", "warlock"};
// The hero's class as last posed: an index into kHeroClasses, -1 not known.
int HeroClass();
// Which rig was last posed as the hero (0 a person's, 1 werewolf, 2 werebear) within the
// last 100 ms; -1 none (framevr::shapeshift::PosedRig).
int PosedForm();
// The weapon attach bones' sizes in this pose as the game animates them ([0] right): ~1 shown,
// ~0 the game hides what hangs there - for vrcam's log.
void AttachSizes(float out[2]);
// A two-handed weapon in the game's own pose (vrcam's log): R attach vs its grip cm, deg; L attach vs its
// grip cm, deg; the two skin origins apart cm; the two attach bones apart cm; R and L attach from the right wrist cm.
void WeaponDiag(float out[14]);   // [12] [13]: the game's L and R attach determinants (< 0 mirrored)   // [10] [11]: OUR final R attach against its grip, cm and deg   // [8] [9]: the body's two_hand_weapon_attach from the wrist's, cm and deg, in the game's pose
#if D2RVR_FIRST_PERSON
// HoldWeaponItem's counters since the last call, for vrcam's log (resets them).
std::string WeaponItemDiag();
// The held weapons whose entity's parent is the hero: their TransformComponent local and world.
std::string WeaponEntityDiag();
#endif

void Set(const Input& in);
// Fresh remote hero snapshot. worldPosition is in game renderer units;
// ECS entity ids are deliberately not exposed as game unit ids.
struct RemoteUpperBody {
    bool nativeAttack=false;
    upperbody::Resolved resolved{};
    uint64_t unit = 0;
    float worldPosition[3] = {};
    int classId = -1;
    float hand[2][3] = {};       // head-relative metres, x right/y up/z back
    float rot[2][4] = {};        // x,y,z,w
    uint32_t handsValid = 0;
    float userHeadM = 1.7f, headPitch = 0, headRoll = 0, yawInModel = 0, worldYaw = 0;
};
void SetRemoteUpperBodies(const RemoteUpperBody* snapshots, size_t count);
#ifdef D2RVR_NATIVE_OPENXR
// The corpse beam (steamvr/corpse_beam.h): the corpse whose drawn body is looked for among the player
// models posed, from vrcam's update thread, and that body's middle in world units once it was seen.
void SetCorpse(const framevr::corpsebeam::Spot& corpse);
bool CorpseMiddle(uint32_t id, float middle[3]);
bool CorpseBody(uint32_t id, float middle[3], float head[3], float* floor);   // and its head, and the floor it lies on
#endif
#ifdef D2RVR_NATIVE_OPENXR
bool ReadLocalResolved(upperbody::Resolved* out, uint32_t worldEpoch, int classId);
#endif

#ifdef D2RVR_NATIVE_OPENXR
// Copied from the render/input thread; skeleton workers never call OpenXR or
// take the transport mutex. Invalid/stale input restores native animation.
void SetMotionBow(bool active, bool drawing, float draw, const float* stringHand=nullptr, const float* bowHand=nullptr,uint32_t stamp=0);
bool MotionBowPosed();
bool MotionBowAnchored();
// Bodies that give way (steamvr/limb_rig.h, [interactions] body_physics): while
// on, each pose of a monster or townsperson within radiusMetres of centre (the hero,
// render units; [bodies] radius, 3 m) is posted for the physics and bent by its answer.
void SetLimbs(bool on, const float centre[3], float unitsPerMetre, float radiusMetres);
// Heads turn to you (steamvr/look_at.h, [gameplay] look_at_you): while on, each pose of a
// monster, mercenary, summon or townsperson within about 7 m of eye (the player's eyes in
// the world, render units) has its neck and head turned to it.
void SetLookAt(bool on, const float eye[3], float unitsPerMetre);
#endif
#if D2RVR_FIRST_PERSON
// Forget the weapon grip: the next calm pose takes it again (F11).
void ResetGrip();
// The hero's forearm as last drawn (side 0 right, 1 left): elbow and wrist,
// and the hand's axis across the arm (turns with the wrist), in BodyWalk's
// hand frame - metres from the head, x right, y up, z back, head yaw only.
// False when the arms have not been posed for a quarter of a second.
bool HeroForearm(int side, float elbow[3], float wrist[3], float across[3]);
// The same forearm, as drawn (hands' offset included), in the frame of the
// controller it was posed from: metres, so a caller with that controller's
// current pose can place things on the drawn arm without the pose's lag.
// palm: the way the palm faces, square to the forearm. False when stale.
bool ForearmOnController(int side, float wrist[3], float elbow[3], float palm[3]);
#endif
// Called by the hook on every pose, before it is used: the camera's yaw and eye
// point in model space from the hero's model matrix as it is NOW. The 10 ms
// copy in Input lagged while the game turned the hero - the body turned part
// of the way and shook. Returns false to keep the Input's values. In: the
// same sign/offset settings vrcam applies (yawInModel = sign*yaw + offset).
// It also hands over the controllers from the same head sample the camera is
// drawn with (the 10 ms copy came from another moment: arms shook on head turns).
using FreshFn = bool (*)(float* yawInModel, float* eyeModel, bool* eyeOk);
using FreshHandsFn = bool (*)(Input* in);   // fills handsValid, hand, rot, userHeadM
void SetFreshHands(FreshHandsFn fn);
void SetFresh(FreshFn fn);
// 0 nothing learned yet, 1 the bind pose is read and used, -1 it did not read as a pose (no lock)
int LockState();
// The hero's eyes standing (model space y, from his own rig - each class has
// its height; a shapeshift form its own, eased over half a second when the rig
// changes) and how far a jump lifts him now (model units, 0 on the ground;
// rawLift: the hips' rise before the stride's bob is cut; settled: the height
// the ease is heading for). False until a pose of the hero has been seen in the last second.
bool HeroEye(float* eyeY, float* lift, float* rawLift = nullptr, float* settled = nullptr, float* scaleEye = nullptr);
#if D2RVR_FIRST_PERSON
// staff_free_left: the staff as last posed - its direction (from the left
// hand's place on it toward the right hand, as the game's grip has them) in
// the head's turn-only frame (x right, y up, z back), and how far apart the
// game's animation holds the two hands (model units). False when no staff has
// been held that way in the last 0.3 s. leftOn: the left hand is on it now.
bool StaffAxis(float dir[3], float* handGap = nullptr, bool* leftOn = nullptr);
// The bone axis the crossbow's stock was laid along last, +-1..3 (x y z); 0 = none yet.
int GunAxis();
// staffHandAuto: the wrist the last grip found the weapon on (0 right, 1 left), -1 the
// attach bones did not tell (staffHand used). scale: the two attach bones' sizes then.
int GripHand(float scale[2] = nullptr);
// [debug] the stretch of shaft or hilt the left hand takes a staff, spear or two-handed sword
// by, as last posed: its two ends, same frame as GunBone. False when none lately (a crossbow's
// line is vrcam's HandRay).
bool GrabLine(float a[3], float b[3]);
// The bone of the weapon in hand as last posed (a crossbow: GunFrame), for vrcam's debug
// drawing: its origin from the eye in metres and its three axes, in the head's turn-only
// frame (x right, y up, z back - as the bridge sends the hands). False when no weapon lately.
bool GunBone(float origin[3], float axes[3][3], unsigned maxAgeMs = 300);
#ifdef D2RVR_NATIVE_OPENXR
struct MeleeWeaponPose {
    float origin[3]{},axis[3]{},player[3]{}; // game world units; axis is normalized
    uint32_t poseStamp=0,worldEpoch=0,heroGeneration=0;
    uint32_t weaponType=0;
    float castingAxis[3]{}; // final visible shaft, including staff's chosen axis/sign
    float gripAxis[3]{}; // collision blade direction relative to its driving controller grip
    float length=0,radius=0; // game world units: a shapeshift form's claw, sized from the drawn paw (0 = by weapon type)
    float tipHead[3]{}; // metres from eye in head frame (x right, y up, z back)
    float dirHead[3]{}; // shaft direction in head frame
    bool flail=false;   // a flail: its contact reaches the head on its chain (steamvr/weapon_reach.h)
};
bool MeleeWeapon(MeleeWeaponPose& out,int hand=0);
bool ShieldWeapon(MeleeWeaponPose& out);
bool ShieldGuardPose(framevr::guard::Pose& out);
// An Assassin's two claws as a guard (guard::Crossed): the pose between them, whether they are crossed, and how
// far apart the blades are (m). False without a claw in each hand or a fresh pose.
bool ClawGuardPose(framevr::guard::Pose& out,bool& crossed,float& apart);
bool CrossbowPose(framevr::crossbow::Pose& out);
// Called after the game's complete attachment/world transform is evaluated.
void CrossbowRendered(uint32_t entity,uintptr_t component,uintptr_t matrix);
void ShieldRendered(uint32_t entity,uintptr_t component,uintptr_t matrix);
// Held items collide: the last first touch that clanked, once - its strength 0..1, the controllers it is felt in
// (bit 0 right, bit 1 left: both when the two items met, one when an item struck the world), and whether the game's
// metal sound goes with it (the two items: a hard knock, held::KnockSoundSpeed, at most every held::KnockSoundGap;
// the world: held::SoundSpeed). False when none waits or it is older than 150 ms. Any thread.
bool TakeHeldClank(float& strength,unsigned& arms,bool& sound);
#endif
#endif
// Where the game's own pose points the hero, in model space (deg, atan2 of each bone's z row):
// root, anim, pelvis - for the facing diagnostics in vrcam's log.
void PoseYaws(float out[3]);
bool Dump(const wchar_t* outPath);
void SetHeroPos(float x, float y, float z);
// Room-scale: the point on the ground under the camera's eyes (world units), where the drawn body
// stands when you have stepped away from the hero's spot; valid false when there is none.
void SetEyeGround(float x, float z, bool valid);

// The hero's TransformComponent in the renderer's ECS (skeletons.cpp, docs/doll_binding.md):
// from the SkeletonInstance the hook identifies as the hero, through its entity, with no memory
// search. comp + 0x00 = local (the model-to-world set for this frame before the poses), + 0x40 =
// world (worked out after the poses), + 0xC0 = parent entity (low 20 bits 0xFFFFF = none).
struct HeroXform { uintptr_t comp = 0; uintptr_t self = 0; uint32_t entity = 0; uint32_t parent = 0xFFFFFFFFu; };
void SetGameBase(uintptr_t base);
// On: the hook notes the hero even while it changes nothing in his pose (needed to find his facing).
void TrackHero(bool on);
// Resolved now (cheap: a few reads; a new SkeletonInstance costs one pass over the storage).
// False with *why set when the chain does not read.
bool HeroTransform(HeroXform* out, const char** why = nullptr);
// Bumped whenever the hero's SkeletonInstance changes: a weapon swap rebuilds his model.
uint32_t HeroGen();
// Any entity's TransformComponent (its layout as HeroXform's comp), and the model instance its ModelComponent
// holds (0: none, or not made yet) - the game-drawn ceiling's units (vr/engine_units.cpp).
bool EntityTransform(uint32_t entity, uintptr_t* comp);
uintptr_t EntityModelInstance(uint32_t entity);
void** OrigSlot();
void* Detour();

}  // namespace skel

namespace skel {void SetInteractionHidden(unsigned handMask);}
