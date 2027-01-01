// Written by Tools/build_beasts.py: resting joints in metres.
static const std::array<Vec3, HydraJoints> HydraRest = { {
	Vec3(0.0000f, 0.0000f, -0.0658f),
	Vec3(0.0000f, 0.8671f, -0.1825f),
	Vec3(0.0000f, 1.7324f, -0.3086f),
	Vec3(0.0000f, 2.6028f, -0.5415f),
	Vec3(0.0000f, 3.4407f, -0.7927f),
	Vec3(0.0000f, 4.2732f, -1.0619f),
	Vec3(0.0000f, 5.1411f, -1.3053f),
	Vec3(0.0000f, 5.9943f, -1.4890f),
	Vec3(0.0000f, 6.8626f, -1.5941f),
	Vec3(0.0000f, 7.7353f, -1.5672f),
	Vec3(0.0000f, 8.5638f, -1.3383f),
	Vec3(0.0000f, 9.2838f, -0.8398f),
	Vec3(0.0000f, 9.7973f, -0.1315f),
	Vec3(0.0000f, 8.8110f, 0.5918f),
} };
constexpr float HydraNeckLength = 10.579f;
static const std::array<Vec3, GriffinJoints> GriffinRest = { {
	Vec3(0.0000f, -0.0210f, 0.0000f),
	Vec3(-0.1208f, -0.0105f, 0.0315f),
	Vec3(-0.2992f, 0.1365f, 0.0315f),
	Vec3(0.1208f, -0.0105f, 0.0315f),
	Vec3(0.2992f, 0.1365f, 0.0315f),
} };
