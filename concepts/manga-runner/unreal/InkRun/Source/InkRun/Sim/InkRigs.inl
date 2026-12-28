// Written by Tools/build_hero.py. Joint positions in metres, in the order of InkAnim.h.
inline Rig HeroRig()
{
	return { { {
		Vec3(0.0000f, 0.9528f, 0.0000f),  // Hips
		Vec3(0.0000f, 1.0730f, 0.0074f),  // Spine
		Vec3(0.0000f, 1.2303f, 0.0074f),  // Chest
		Vec3(0.0000f, 1.5318f, -0.0148f),  // Neck
		Vec3(0.0000f, 1.6058f, -0.0037f),  // Head
		Vec3(0.0000f, 1.7298f, -0.0148f),  // Hair
		Vec3(0.0000f, 1.5262f, -0.0740f),  // Hood
		Vec3(-0.1018f, 1.2765f, -0.1332f),  // Bag
		Vec3(-0.0518f, 1.4893f, -0.0111f),  // ClavL
		Vec3(-0.2072f, 1.4652f, -0.0259f),  // ArmL
		Vec3(-0.3145f, 1.2432f, -0.0296f),  // ForeL
		Vec3(-0.4144f, 1.0286f, 0.0148f),  // HandL
		Vec3(0.0518f, 1.4893f, -0.0111f),  // ClavR
		Vec3(0.2072f, 1.4652f, -0.0259f),  // ArmR
		Vec3(0.3145f, 1.2432f, -0.0296f),  // ForeR
		Vec3(0.4144f, 1.0286f, 0.0148f),  // HandR
		Vec3(-0.1036f, 0.9028f, -0.0037f),  // ThighL
		Vec3(-0.1406f, 0.5328f, 0.0074f),  // ShinL
		Vec3(-0.1591f, 0.1628f, -0.0444f),  // FootL
		Vec3(-0.1739f, 0.0444f, 0.1073f),  // ToeL
		Vec3(0.1036f, 0.9028f, -0.0037f),  // ThighR
		Vec3(0.1406f, 0.5328f, 0.0074f),  // ShinR
		Vec3(0.1591f, 0.1628f, -0.0444f),  // FootR
		Vec3(0.1739f, 0.0444f, 0.1073f),  // ToeR
	} } };
}
