//------------------------------------------------------------------------------------------------
//! Picture-in-picture sight whose range marks are worked out from the chambered round, not from the authored
//! angles. Do not mix with generated angles on one weapon: BallisticTable is the coarser AI table and reads
//! about 0.23 degrees high at 100 m.
//------------------------------------------------------------------------------------------------
[EntityEditorProps(category: "GameScripted/Weapon/Sights", description: "PIP sights ranged against the chambered round.", color: "0 0 255 255")]
class RK29_LauncherSightsComponentClass : RHS_2DPIPSightsComponentClass
{
}

//------------------------------------------------------------------------------------------------
class RK29_LauncherSightsComponent : RHS_2DPIPSightsComponent
{
	// The last answer, kept while the chamber is empty: going back to the authored angle would jolt the
	// picture after a shot.
	protected float m_fSolvedDistance = -1;
	protected float m_fSolvedPitch;

	//------------------------------------------------------------------------------------------------
	protected override float GetCameraPitchTarget()
	{
		float authored = super.GetCameraPitchTarget();

		SCR_2DOpticsComponentClass data = SCR_2DOpticsComponentClass.Cast(GetComponentData(GetOwner()));
		if (!data || data.GetZeroType() != SCR_EPIPZeroingType.EPZ_CAMERA_TURN)
			return authored;

		float distance = GetCurrentSightsRange()[1];
		if (distance <= 0)
			return authored;

		float pitch;
		if (SolvePitch(distance, pitch))
		{
			m_fSolvedDistance = distance;
			m_fSolvedPitch = pitch;
			return pitch;
		}

		// nothing chambered, or past the round's maximum range: keep this mark's last answer
		if (distance == m_fSolvedDistance)
			return m_fSolvedPitch;

		return authored;
	}

	//------------------------------------------------------------------------------------------------
	//! Camera pitch in degrees. False when the ballistics cannot answer.
	protected bool SolvePitch(float distance, out float outPitch)
	{
		BaseMuzzleComponent muzzle = CurrentMuzzle();
		if (!muzzle)
			return false;

		float travelTime;
		float aimHeight = BallisticTable.GetAimHeightOfNextProjectile(distance, travelTime, muzzle, true);

		// past the round's maximum range the engine returns a negative time and a height that reads as a
		// valid angle; an empty chamber answers the same
		if (travelTime <= 0)
			return false;

		float angle = Math.Atan2(aimHeight, distance);
		if (angle <= 0)
			return false;

		// negative, as the authored angles are: the camera pitches down, and bringing the reticle back up
		// raises the tube
		outPitch = -angle * Math.RAD2DEG;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Walks up the parents, as SCR_2DOpticsComponent.GetCameraLocalTransform does: an optic can sit on
	//! another attachment's rail.
	protected BaseMuzzleComponent CurrentMuzzle()
	{
		IEntity node = GetOwner();
		while (node)
		{
			BaseWeaponComponent weapon = BaseWeaponComponent.Cast(node.FindComponent(BaseWeaponComponent));
			if (weapon)
				return weapon.GetCurrentMuzzle();

			node = node.GetParent();
		}

		return null;
	}
}
