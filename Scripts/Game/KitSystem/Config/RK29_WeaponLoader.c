//------------------------------------------------------------------------------------------------
//! Per-gun takeover of loading a chamber (RK29_WeaponDef.m_Loader); none = the standard steps.
//! One stateless instance per weapon def, shared by menu, preview and server. This file is vanilla
//! API only; a loader written against another mod's API lives in a file of its own
//! (RK29_ChungusShotgunLoaders.c).
//! DO NOT change a hook's parameters - add a field to its context instead.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
//! What PlanLoad is asked with, and where it answers. Read-only apart from the answer fields.
class RK29_LoadContext
{
	RK29_KitSetup m_Setup;
	string m_sWeaponId;
	ResourceName m_sWeapon;
	RK29_ELoadedSeat m_eSeat;
	RK29_ResolvedGroup m_Group; // the ammo group feeding m_eSeat
	array<int> m_aCounts;       // per entry of m_Group: the player's totals
	int m_iSeatedEntry = -1;    // index in m_Group of the row the loaded selector marks; -1 = none, or not this group's

	// the answer: m_iRounds of entry m_iEntry go into the gun. The core clamps to what was picked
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
//! What Seat is asked with. m_Seated is what the gun spawned in the chamber's well, or null.
//! m_Order.m_sPrefab is the round of the entry PlanLoad chose (empty on a zero-round order).
class RK29_SeatContext
{
	IEntity m_Weapon;
	IEntity m_Seated;
	BaseMuzzleComponent m_Muzzle;
	RK29_LoadedPick m_Order;
	int m_iPlayerId;
}

//------------------------------------------------------------------------------------------------
//! The defaults take over nothing.
[BaseContainerProps()]
class RK29_WeaponLoader
{
	//------------------------------------------------------------------------------------------------
	//! The one decision, per chamber. Where it says yes: the rounds come from PlanLoad, Seat seats
	//! them, nothing feeding the chamber deducts a magazine of its own, and a gun the kit feeds
	//! nothing is seated with zero rounds instead of emptied. Where it says no, the other hooks are
	//! never called.
	bool TakesOver(RK29_ELoadedSeat seat)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Asked only where TakesOver says yes: is the loaded-round picker still offered over this
	//! chamber? Yes = the player's mark reaches PlanLoad as m_iSeatedEntry, and the mark is never
	//! left on an empty row - a chamber this loader fills is never fielded empty on purpose.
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
	//! Fill ctx.m_iEntry / ctx.m_iRounds. False = leave the gun as it spawned, every round carried.
	bool PlanLoad(notnull RK29_LoadContext ctx)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Put ctx.m_Order.m_iRounds into the gun, in place of the delete-and-spawn. False = nothing seated.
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