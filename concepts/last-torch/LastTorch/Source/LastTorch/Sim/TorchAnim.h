// Full-body character animation: plain C++17, evaluated the same way in the engine, the tests and the preview.
// Every motion fills one list of controls (hips, spine, feet, arms). Changing motion never cuts: the difference is
// carried over and dies away, so a slide can start halfway through a stride. Feet are placed with two-bone IK and
// travel back at exactly ground speed while they touch the road, so they never skate.
#pragma once

#include "TorchTypes.h"

#include <array>

namespace Torch
{
	struct Quat
	{
		float x = 0.f, y = 0.f, z = 0.f, w = 1.f;
		Quat operator*(const Quat& o) const;
		Quat Inverse() const { return { -x, -y, -z, w }; }
		Vec3 Rotate(const Vec3& v) const;
		static Quat Axis(const Vec3& UnitAxis, float Radians);
		static Quat FromTo(const Vec3& A, const Vec3& B);                 // shortest turn from one direction to another
		static Quat Basis(const Vec3& X, const Vec3& Y, const Vec3& Z);   // columns of a rotation
	};

	enum Joint : uint8_t
	{
		Hips, Spine, Chest, Neck, Head, Hair, Hood, Bag,
		ClavL, ArmL, ForeL, HandL, ClavR, ArmR, ForeR, HandR,
		ThighL, ShinL, FootL, ToeL, ThighR, ShinR, FootR, ToeR, JointCount
	};
	extern const std::array<int, JointCount> JointParent;
	extern const std::array<const char*, JointCount> JointName;

	/// Where the joints sit in the bind pose, in metres, standing on y = 0 and facing +z.
	struct Rig { std::array<Vec3, JointCount> At; };
	Rig Heroine();
	/// The torch in her right hand: where she grips it and which way its flame end points.
	struct TorchHold { Vec3 Grip, Up; };

	/// The result: each joint's turn away from the bind pose and its position, both in world axes.
	/// A vertex bound to joint j moves to Turn[j].Rotate(v - Rig.At[j]) + At[j].
	struct BodyPose { std::array<Quat, JointCount> Turn; std::array<Vec3, JointCount> At; };

	enum class Move : uint8_t { Idle, Run, Jump, Flip, Slide, Crash, Uppercut, SpinKick, Smash, Crouch, Stumble, Cheer, Fly, Surf };   // blows land at T = .5

	struct AnimInput
	{
		Move Now = Move::Run;
		float T = 0.f;            // progress of a jump or slide 0..1, seconds for a crash or idle
		float Speed = 13.f;       // metres per second along the road
		float Dash = 0.f;         // 0..1, how far into the power sprint
		float LaneX = 0.f, Height = 0.f;
		float Torch = 1.f;        // 0..1, how far the right arm is holding the torch up
		float Guard = 0.f;        // 0..1, how far the left arm is holding a shield up
		float LaneV = 0.f, LaneTo = 0.f;   // sideways speed, and the lane he is heading for: he looks and leans before he gets there
	};

	class BodyAnimator
	{
	public:
		explicit BodyAnimator(const Rig& R);
		const BodyPose& Tick(const AnimInput& In, float Dt);
		const BodyPose& Pose() const { return Out; }
		TorchHold Hold() const;
		float Phase() const { return Cycle; }                              // 0..1; the left foot lands at 0, the right at 0.5
		/// True on the frame he pushes off into a new lane; the side is -1 for left, +1 for right.
		bool PushedOff(int& Side) const { Side = PushSide; return bPushed; }
		bool FootLanded(int Side) const { return bLanded[static_cast<size_t>(Side)]; }   // this frame, for dust and sound

		enum Control : uint8_t
		{
			HipY, HipZ, Pitch, Yaw, Roll, SpinePitch, SpineYaw, SpineRoll, HeadPitch, HeadYaw,
			FootLX, FootLY, FootLZ, FootLTurn, ToeLBend, FootRX, FootRY, FootRZ, FootRTurn, ToeRBend,
			ArmLSwing, ArmLOut, ElbowL, ArmLIn, ArmRSwing, ArmROut, ElbowR, ArmRIn, Spin, ControlCount
		};
		using Controls = std::array<float, ControlCount>;

	private:
		void Running(Controls& C, const AnimInput& In) const;
		void Leg(float U, const AnimInput& In, float& Y, float& Z, float& Turn, float& Bend) const;
		void Solve(const Controls& C, const AnimInput& In, float Dt);
		float Contact(float Speed) const;                                  // share of the cycle one foot is on the ground
		float Period(float Speed, float Dash) const;
		void Sidestep(const AnimInput& In, float Dt);

		Rig R; BodyPose Out;
		float LegLength = 0.85f, AnkleY = 0.09f, Cycle = 0.f,  LandDip = 0.f, LandSpeed = 0.f;
		bool bFirst = true, bAir = false; std::array<bool, 2> bLanded{ { false, false } };
		Move Last = Move::Run;
		Glide Lean, Twist, Gaze, Hop, Sink; std::array<Glide, 2> Stride; std::array<float, 2> FootAt{}, FootFrom{}; std::array<bool, 2> bPlanted{ { false, false } };
		float OldTo = 0.f; bool bPushed = false; int PushSide = 0;
		float Held = 1.f;
		Controls Shown{}, Speed{}, Carry{}, CarrySpeed{}; float CarryT = 9.f;
		struct Loose { Joint Which; Vec3 Tip; float Stiff, Damp, Drag, Most; Vec3 Off, Vel, LastAt; };
		std::vector<Loose> Loosely;
	};
}
