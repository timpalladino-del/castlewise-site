// Written by Tools/build_hero.py. Joint positions in metres, in the order of TorchAnim.h, and where the torch sits in her hand.
inline Rig HeroRig()
{
	return { { {
		Vec3(0.0000f, 0.8460f, 0.0504f),  // Hips
		Vec3(0.0000f, 0.9810f, 0.0468f),  // Spine
		Vec3(0.0000f, 1.1250f, 0.0324f),  // Chest
		Vec3(0.0000f, 1.3356f, 0.0324f),  // Neck
		Vec3(0.0000f, 1.4130f, 0.0504f),  // Head
		Vec3(0.0000f, 1.6650f, -0.0036f),  // Hair
		Vec3(0.0000f, 1.3230f, -0.0540f),  // Hood
		Vec3(0.0000f, 0.9000f, 0.1440f),  // Bag
		Vec3(-0.0468f, 1.2996f, 0.0288f),  // ClavL
		Vec3(-0.1512f, 1.2600f, 0.0180f),  // ArmL
		Vec3(-0.2700f, 1.0584f, 0.0252f),  // ForeL
		Vec3(-0.3816f, 0.8892f, 0.0648f),  // HandL
		Vec3(0.0468f, 1.2996f, 0.0288f),  // ClavR
		Vec3(0.1512f, 1.2600f, 0.0180f),  // ArmR
		Vec3(0.2700f, 1.0584f, 0.0252f),  // ForeR
		Vec3(0.3816f, 0.8892f, 0.0648f),  // HandR
		Vec3(-0.0936f, 0.7920f, 0.0612f),  // ThighL
		Vec3(-0.1080f, 0.4644f, 0.0684f),  // ShinL
		Vec3(-0.1296f, 0.1404f, 0.0072f),  // FootL
		Vec3(-0.1404f, 0.0432f, 0.1224f),  // ToeL
		Vec3(0.0936f, 0.7920f, 0.0612f),  // ThighR
		Vec3(0.1080f, 0.4644f, 0.0684f),  // ShinR
		Vec3(0.1296f, 0.1404f, 0.0072f),  // FootR
		Vec3(0.1404f, 0.0432f, 0.1224f),  // ToeR
	} } };
}
static const Vec3 HeroGrip(0.3786f, 0.8345f, 0.0716f), HeroGripAxis(-0.0707f, 0.1263f, 0.9786f);
