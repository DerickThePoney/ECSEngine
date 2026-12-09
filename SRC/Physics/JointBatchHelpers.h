#pragma once

namespace ECSEngine
{
namespace Physics
{

// Fraction of the constraint error removed per step. The velocity bias divides this by dt,
// so one integration removes that fraction. The position pass uses the fraction directly.
static constexpr float JOINT_BAUMGARTE = 0.3f;
// Errors smaller than this are left alone. 5 mm, and 2 degrees.
static constexpr float JOINT_LINEAR_SLOP = 0.005f;
static constexpr float JOINT_ANGULAR_SLOP = 2.f * Pi() / 180.f;
// Position iterations. Each one multiplies the remaining excess by (1 - JOINT_BAUMGARTE).
static constexpr int JOINT_POSITION_ITERATIONS = 8;

// Working pose for the position pass. center is the center of mass in world.
// invInertiaLocal is the body tensor. invInertiaWorld is rebuilt after every correction,
// because the next axis is solved in world space.
struct JointPositionBody
{
    vec3 center;
    quat orientation;
    float invMass = 0.f;
    mat3 invInertiaLocal;
    mat3 invInertiaWorld;
};

// Velocity constraint for one linear axis ei.
// M_effi is 1 / K, where K is how much the anchors' relative velocity changes per unit impulse.
// biasi is (JOINT_BAUMGARTE / dt) * Ci, or zero when |Ci| is inside the linear slop.
// Ci is one component of xB - xA. Positive means B's anchor is ahead of A's on ei.
void ComputeJointConstraintForI(float& M_effi, float& biasi, vec3 ei, float Ci, float invMassA, float invMassB, const mat3& IA, const mat3& IB,
                                const vec3& rA, const vec3& rB, float parDT);

// One velocity impulse: dLambda = -M_eff * (relative speed + bias).
// PointImpulseI accumulates it across iterations and frames (the warm start).
// Pi is only this iteration's delta, which is what gets applied to the velocities.
void ComputeJointImpulseForI(float& PointImpulseI, float& Pi, float v_reli, float M_effi, float biasi);

// Hinge-stop velocity bias. The stop impulse is clamped to >= 0, and the upper stop flips its axis to -aA,
// so a positive impulse pushes back into the range on both sides. That only happens when the bias is negative.
// A positive bias at the upper stop makes a negative impulse, the clamp drops it, and a resting leg is not held.
// The 0.1 keeps this velocity correction soft. The position pass uses the full JOINT_BAUMGARTE fraction.
float JointLimitBias(float signedC, float dt);

mat3 JointInvInertiaWorld(const mat3& invInertiaLocal, const quat& orientation);
void JointLoadPositionBody(JointPositionBody& out, const vec3& center, const quat& orientation, float invMass, const mat3& invInertiaLocal);
// Write the corrected center back, and rebuild the body origin from it.
// GetTransform() is Translation(FPosition) * orientation, so a center that moved without FPosition
// makes the next anchor query disagree with the center of mass.
void JointStorePositionBody(vec3& position, vec3& centerOfMassWorld, quat& orientation, const vec3& comLocal, const JointPositionBody& solved);
vec3 JointRotate(const quat& orientation, const vec3& localVector);
// Weld error: rotation of B relative to A, minus the relative orientation stored when the weld was created.
// The vector is in A's local frame (x about A's X). A total angle under the angular slop returns zero.
vec3 JointWeldAngularError(const quat& orientationA, const quat& orientationB, const quat& bindRelative);
// Signed spin of B about A's hinge axis, relative to referenceAngle.
// Positive by the right-hand rule around aA. unwrapRef is the previous angle, so the result stays continuous across +-pi.
float HingeAngle(const quat& orientationA, const quat& orientationB, const vec3& axisALocal, const vec3& refALocal, const vec3& refBLocal, float referenceAngle, float unwrapRef);

// One position axis. Returns false when the error is inside slop or the effective mass is singular.
// bAngular: pure torque along axis, rA and rB are ignored.
// Otherwise: linear impulse along axis, applied at the anchor offsets rA and rB, which also rotates the bodies.
// A positive C produces a negative impulse, so A moves forward along axis and B moves backward, and the gap closes.
bool ApplyJointPositionAxis(JointPositionBody& A, JointPositionBody& B, const vec3& rA, const vec3& rB, const vec3& axis, float C, float slop, bool bAngular);

// Anchor error on X, Y and Z from one shared separation (xB - xA). The three impulses are summed and applied once.
// Applying an axis before the next one is computed would change r and the separation the next axis measures.
bool ApplyJointPointSeparation(JointPositionBody& A, JointPositionBody& B, const vec3& rA, const vec3& rB, const vec3& separation);

// Weld's three rotational locks, in A's frame, one at a time. The error is remeasured after each axis.
bool ApplyWeldAngularPosition(JointPositionBody& A, JointPositionBody& B, const quat& bindRelative);

// Keep the two hinge axes on top of each other. The torque swings the pin into line and does not target the spin around it.
bool ApplyHingeSwingPosition(JointPositionBody& A, JointPositionBody& B, const vec3& axisALocal, const vec3& axisBLocal);

// Pull theta back into [lower, upper] when it is outside by more than the angular slop. Inside the range, including the slop band, nothing moves.
bool ApplyHingeStopPosition(JointPositionBody& A, JointPositionBody& B, const vec3& axisALocal, const vec3& refALocal, const vec3& refBLocal, float referenceAngle, float lower, float upper, float unwrapRef);

quat JointQuatConjugate(const quat& q);
// Axis * angle for a quaternion, folded so the angle is in [0, pi]. Under the angular slop the result is zero.
vec3 JointQuatToRotVec(quat q);
// Two unit axes perpendicular to a, and to each other.
void JointComputeBasis(const vec3& a, vec3& b, vec3& c);
// Move a onto the turn of ref, so a sequence of angles does not jump by 2pi at the branch cut.
float JointUnwrapAngle(float a, float ref);

} // namespace Physics
} // namespace ECSEngine
