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
		Vec3(0.0000f, 1.5263f, -0.0740f),  // Hood
		Vec3(-0.1018f, 1.2765f, -0.1332f),  // Bag
		Vec3(-0.0518f, 1.4892f, -0.0111f),  // ClavL
		Vec3(-0.2072f, 1.4652f, -0.0259f),  // ArmL
		Vec3(-0.3145f, 1.2432f, -0.0296f),  // ForeL
		Vec3(-0.4144f, 1.0286f, 0.0148f),  // HandL
		Vec3(0.0518f, 1.4892f, -0.0111f),  // ClavR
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
inline Rig CrewRig()
{
	return { { {
		Vec3(0.0000f, 0.9595f, -0.0152f),  // Hips
		Vec3(0.0000f, 1.1020f, -0.0190f),  // Spine
		Vec3(0.0000f, 1.2730f, -0.0266f),  // Chest
		Vec3(0.0000f, 1.5808f, -0.0114f),  // Neck
		Vec3(0.0000f, 1.6568f, 0.0038f),  // Head
		Vec3(0.0000f, 1.7575f, -0.0228f),  // Hair
		Vec3(0.0000f, 1.5770f, -0.0855f),  // Hood
		Vec3(0.0000f, 1.3110f, -0.1520f),  // Bag
		Vec3(-0.0532f, 1.5200f, -0.0190f),  // ClavL
		Vec3(-0.1976f, 1.4630f, -0.0380f),  // ArmL
		Vec3(-0.3534f, 1.2312f, -0.0228f),  // ForeL
		Vec3(-0.4712f, 1.0355f, 0.0266f),  // HandL
		Vec3(0.0532f, 1.5200f, -0.0190f),  // ClavR
		Vec3(0.1976f, 1.4630f, -0.0380f),  // ArmR
		Vec3(0.3534f, 1.2312f, -0.0228f),  // ForeR
		Vec3(0.4712f, 1.0355f, 0.0266f),  // HandR
		Vec3(-0.1140f, 0.9082f, -0.0152f),  // ThighL
		Vec3(-0.1558f, 0.5415f, -0.0190f),  // ShinL
		Vec3(-0.1900f, 0.1615f, -0.0532f),  // FootL
		Vec3(-0.2128f, 0.0456f, 0.0988f),  // ToeL
		Vec3(0.1140f, 0.9082f, -0.0152f),  // ThighR
		Vec3(0.1558f, 0.5415f, -0.0190f),  // ShinR
		Vec3(0.1900f, 0.1615f, -0.0532f),  // FootR
		Vec3(0.2128f, 0.0456f, 0.0988f),  // ToeR
	} } };
}
