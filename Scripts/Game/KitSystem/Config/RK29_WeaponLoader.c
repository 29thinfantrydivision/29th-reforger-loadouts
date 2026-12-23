//------------------------------------------------------------------------------------------------
//! Per-gun takeover of loading a chamber (RK29_WeaponDef.m_Loader); none = the standard steps. One stateless
//! instance per weapon def, shared by menu, preview and server. Do not change a hook's parameters, which
//! every loader overrides: add a field to its context. A loader for another mod's API gets a file of its own.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
//! Read-only to a loader, apart from the answer.
class RK29_LoadContext
{
	RK29_KitSetup m_Setup;
	string m_sWeaponId;
	ResourceName m_sWeapon;
	RK29_ELoadedSeat m_eSeat;
	RK29_ResolvedGroup m_Group; // the ammo group feeding m_eSeat
	array<int> m_aCounts;       // per entry of m_Group: the player's totals
	int m_iSeatedEntry = -1;    // the row marked as loaded; -1 = none, or not in this group

	// the answer: m_iRounds of entry m_iEntry go into the gun; the caller clamps them to what was picked
	int m_iEntry = -1;
	int m_iRounds;

	//------------------------------------------------------------------------------------------------
	int FallbackEntry()
	{
		if (m_aCounts.IsIndexValid(m_iSeatedEntry) && m_aCounts[m_iSeatedEntry] > 0)
			return m_iSeatedEntry;

		foreach (int i, RK29_ResolvedEntry e : m_Group.m_aEntries)
		{
			if (e && e.m_bDefault && m_aCounts.IsIndexValid(i) && m_aCounts[i] > 0)
				return i;
		}

		foreach (int j, int count : m_aCounts)
		{
			if (count > 0)
				return j;
		}

		return -1;
	}
}

//------------------------------------------------------------------------------------------------
//! m_Seated is what the gun spawned in the chamber's well, or null. m_Order.m_sPrefab is empty on a
//! zero-round order.
class RK29_SeatContext
{
	IEntity m_Weapon;
	IEntity m_Seated;
	BaseMuzzleComponent m_Muzzle;
	RK29_LoadedPick m_Order;
	int m_iPlayerId;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps()]
class RK29_WeaponLoader
{
	//------------------------------------------------------------------------------------------------
	//! Yes = the rounds come from PlanLoad, Seat seats them (zero for a gun the kit feeds nothing), and no
	//! magazine is deducted for this chamber. No = the other hooks are never called.
	bool TakesOver(RK29_ELoadedSeat seat)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Asked only where TakesOver says yes. Yes = the player still marks the loaded round, which reaches
	//! PlanLoad as m_iSeatedEntry and never stays on an empty row.
	bool OffersLoadedPick(RK29_ELoadedSeat seat)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	bool OffersLoadOrder(RK29_ELoadedSeat seat)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! False = leave the gun as it spawned, and every round is carried.
	bool PlanLoad(notnull RK29_LoadContext ctx)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Runs in place of the delete-and-spawn. False = nothing seated.
	bool Seat(notnull RK29_SeatContext ctx)
	{
		return false;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps()]
class RK29_EmptyMagazineLoader : RK29_WeaponLoader
{
	//------------------------------------------------------------------------------------------------
	override bool TakesOver(RK29_ELoadedSeat seat)
	{
		return seat == RK29_ELoadedSeat.OWN_MUZZLE;
	}

	//------------------------------------------------------------------------------------------------
	override bool Seat(notnull RK29_SeatContext ctx)
	{
		if (!ctx.m_Weapon || !ctx.m_Seated || !ctx.m_Muzzle)
			return false;

		RplComponent rpl = RplComponent.Cast(ctx.m_Seated.FindComponent(RplComponent));
		if (rpl && rpl.IsProxy())
			return false;

		BaseMagazineComponent magazine = BaseMagazineComponent.Cast(
			ctx.m_Seated.FindComponent(BaseMagazineComponent));
		if (!magazine)
			return false;

		if (magazine.GetAmmoCount() > 0)
			magazine.SetAmmoCount(0);

		for (int i = 0, n = ctx.m_Muzzle.GetBarrelsCount(); i < n; i++)
		{
			if (ctx.m_Muzzle.IsBarrelChambered(i))
				ctx.m_Muzzle.ClearChamber(i);
		}

		return true;
	}
}