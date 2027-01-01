// The Last Torch, game core: plain C++17, no Unreal types, so it compiles and is tested outside the engine.
// Axes are metres with x right, y up, z ahead of the hero. Game/TorchConvert.h turns them into Unreal centimetres.
#pragma once

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace Torch
{
	struct Vec3
	{
		float x = 0.f, y = 0.f, z = 0.f;
		Vec3() = default;
		Vec3(float X, float Y, float Z) : x(X), y(Y), z(Z) {}
		Vec3 operator+(const Vec3& o) const { return { x + o.x, y + o.y, z + o.z }; }
		Vec3 operator-(const Vec3& o) const { return { x - o.x, y - o.y, z - o.z }; }
		Vec3 operator*(float s) const { return { x * s, y * s, z * s }; }
		float Length() const { return std::sqrt(x * x + y * y + z * z); }
	};

	/// sRGB colour, 0..1.
	struct Colour
	{
		float r = 1.f, g = 1.f, b = 1.f, a = 1.f;
		Colour() = default;
		Colour(float R, float G, float B, float A = 1.f) : r(R), g(G), b(B), a(A) {}
		Colour WithAlpha(float A) const { return { r, g, b, A }; }
	};

	inline float Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
	inline Vec3 Cross(const Vec3& a, const Vec3& b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
	inline Vec3 Unit(const Vec3& v, const Vec3& Else = Vec3(0.f, 1.f, 0.f)) { const float L = v.Length(); return L > 1e-5f ? v * (1.f / L) : Else; }

	inline float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
	inline float Clamp01(float v) { return Clamp(v, 0.f, 1.f); }
	inline float Lerp(float a, float b, float t) { return a + (b - a) * Clamp01(t); }
	inline float MoveTowards(float a, float b, float step) { return std::fabs(b - a) <= step ? b : a + (b > a ? step : -step); }
	inline Vec3 Lerp(const Vec3& a, const Vec3& b, float t) { return a + (b - a) * Clamp01(t); }
	inline float Smooth01(float t) { t = Clamp01(t); return t * t * (3.f - 2.f * t); }
	inline Colour Lerp(const Colour& a, const Colour& b, float t) { return { Lerp(a.r, b.r, t), Lerp(a.g, b.g, t), Lerp(a.b, b.b, t), Lerp(a.a, b.a, t) }; }

	/// Moves to a target with no sudden start, stop or overshoot. A new target part-way keeps the speed it already has.
	struct Glide
	{
		float x = 0.f, v = 0.f;
		void Reset(float At) { x = At; v = 0.f; }
		void To(float Target, float Quickness, float Dt)
		{
			const float d = x - Target, c = v + Quickness * d, e = std::exp(-Quickness * Dt);
			x = Target + (d + c * Dt) * e; v = (v - Quickness * c * Dt) * e;
		}
	};

	enum class Swipe : uint8_t { None, Left, Right, Up, Down };

	/// Small deterministic generator, so a seed replays a run exactly on every platform.
	class Random
	{
	public:
		explicit Random(uint64_t Seed = 1) { Reset(Seed); }
		void Reset(uint64_t Seed) { State = Seed * 0x9E3779B97F4A7C15ull + 0xD1B54A32D192ED03ull; Next(); Next(); }
		uint32_t Next()
		{
			State ^= State >> 12; State ^= State << 25; State ^= State >> 27;
			return static_cast<uint32_t>((State * 0x2545F4914F6CDD1Dull) >> 32);
		}
		float Value() { return static_cast<float>(Next() >> 8) / 16777216.f; }                 // [0, 1)
		float Range(float A, float B) { return A + (B - A) * Value(); }
		int Index(int Count) { return Count <= 0 ? 0 : static_cast<int>(Next() % static_cast<uint32_t>(Count)); }
	private:
		uint64_t State = 1;
	};

	/// 12345 -> "12,345"
	std::string Thousands(long long n);
}
