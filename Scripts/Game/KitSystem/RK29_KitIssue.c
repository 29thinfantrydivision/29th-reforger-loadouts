//------------------------------------------------------------------------------------------------
//! Turns an offer and its picks into the kit that is put on a body.
//------------------------------------------------------------------------------------------------
class RK29_KitIssue
{
	//------------------------------------------------------------------------------------------------
	//! The offer's answers laid over a copy of `base`, the kit as its file composes it. A null or
	//! empty offer leaves the copy as it is.
	//!
	//! Every attachment order carries a seat probe, never mounted and never carried: FindSeatFor answers which
	//! seat this group's contents would take, which is what still points at a seat on a None. A
	//! prefab, not a slot-type string, because one string cannot carry both a group's seat and its
	//! optics identity - the SMAW's MBS sits in RHS's AttachmentMBS, which descends from no optics
	//! class, so a group declaring "AttachmentOptics" could never empty it.
	static RK29_ResolvedKit Resolve(notnull RK29_KitStruct base, RK29_KitOffer offer)
	{
		RK29_ResolvedKit resolved = new RK29_ResolvedKit();
		resolved.m_Kit = base.DeepCopy();
		if (offer && !offer.m_aGroups.IsEmpty())
			Issue(resolved, offer);

		RK29_AttachmentOrders.AddIronsOnlyOrders(resolved, offer);
		return resolved;
	}

	//------------------------------------------------------------------------------------------------
	//! Guns first, since what a gun brings binds to its slot; then one group at a time.
	protected static void Issue(notnull RK29_ResolvedKit resolved, notnull RK29_KitOffer offer)
	{
		RK29_KitStruct kit = resolved.m_Kit;
		TakeGuns(kit, offer.Claims());

		RK29_Specialty specialty = offer.m_Context.m_SideKit.m_Specialty;
		if (specialty)
			RK29_KitCompose.AddTraits(specialty, kit);

		foreach (RK29_ResolvedGroup g : offer.m_aGroups)
		{
			// a pick that only decides which other groups are here issues nothing itself
			if (!g || g.IsWeaponGroup() || g.IsGearSetGroup() || g.IsSpecialtyGroup())
				continue;

			// a group owned by a weapon that did not make it into the kit offers nothing
			if (g.m_sOwnerWeapon != "" && !offer.Claims().m_mSlotOfGun.Contains(g.m_sOwnerWeapon))
				continue;

			if (g.m_bLoaded)
			{
				RK29_ChamberOrders.ApplyLoadedGroup(resolved, offer, g);
			}
			else if (g.IsFacePaintGroup())
			{
				kit.m_eFacePaint = RK29_GroupAnswer.FacePaintAnswer(g, offer.m_aPicks);
			}
			else if (g.IsAttachmentGroup())
			{
				RK29_AttachmentOrder order = RK29_AttachmentOrders.AttachmentOrderFor(kit, offer, g);
				if (order)
					resolved.m_aOrders.Insert(order);
			}
			else if (g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
			{
				ApplyExclusiveItemGroup(kit, offer, g);
			}
			else
			{
				ApplyCountedItemGroup(resolved, offer, g);
			}
		}

		RK29_AttachmentOrders.ClearBarredFittedParts(resolved, offer);
		ClearWithheldGarmentParts(kit, offer.m_Context);
		RK29_ChamberOrders.ClearUnfedMuzzles(resolved, offer);
	}

	//------------------------------------------------------------------------------------------------
	protected static void TakeGuns(notnull RK29_KitStruct kit, notnull RK29_WeaponClaims claims)
	{
		foreach (string unplaced : claims.m_aUnplaced)
		{
			Print(string.Format("[RK29] config ERROR - no free weapon slot for '%1' (%2)",
				unplaced, kit.m_sKitName), LogLevel.ERROR);
		}
		foreach (string repeated : claims.m_aRepeated)
		{
			Print(string.Format("[RK29] weapon id '%1' is claimed by more than one group"
				+ " (%2) - attachment orders and loaded-round picks bind to the first claim. The"
				+ " second claim is in no weaponSlots entry, so ClearUnfedMuzzles never clears that"
				+ " gun's chamber and AttachmentOrderFor drops its orders",
				repeated, kit.m_sKitName), LogLevel.WARNING);
		}

		foreach (int slot, ResourceName gun : claims.m_mGuns)
		{
			kit.m_mWeapons.Set(slot, gun);
			if (slot == 0)
				kit.m_sPrimaryWeapon = gun;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ClearWithheldGarmentParts(notnull RK29_KitStruct kit, notnull RK29_OfferContext ctx)
	{
		if (ctx.m_TagsOff.IsEmpty())
			return;

		foreach (string wornSlot, ResourceName garment : kit.m_mClothing)
		{
			array<string> slots = RK29_GarmentFacts.EnabledClothSlotsOf(garment);
			foreach (string slotName : slots)
			{
				string key = RK29_KitStruct.GarmentSlotKey(wornSlot, slotName);
				if (kit.m_mGarmentAttachments.Contains(key))
					continue;
				ResourceName part = RK29_GarmentFacts.GarmentSlotPart(garment, slotName);
				if (RK29_GroupResolver.IsGarmentPartWithheld(ctx, slotName, part))
					kit.m_mGarmentAttachments.Set(key, ResourceName.Empty);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ApplyExclusiveItemGroup(notnull RK29_KitStruct kit,
		notnull RK29_KitOffer offer, notnull RK29_ResolvedGroup g)
	{
		RK29_ResolvedEntry chosen = RK29_GroupAnswer.ExclusiveAnswer(g, offer.m_aPicks);
		if (!chosen)
		{
			// None on a worn slot is a decision, not an absence: the slot is cleared, or the body
			// prefab's own garment would stay on under a picker that says None
			if (g.m_sWornSlot != "")
				kit.m_mClothing.Remove(g.m_sWornSlot);
			return;
		}

		RK29_WeaponAmmo one = RowFor(chosen, 1, g, offer.m_Context.m_Setup);
		if (!one)
			return;

		array<ref RK29_WeaponAmmo> single = {};
		single.Insert(one);
		RK29_KitCompose.EmitAmmo(kit, single, offer.m_Context.m_Setup);
	}

	//------------------------------------------------------------------------------------------------
	//! A COUNTED or BUDGETED group's counts, issued as cargo. The group states totals, so what
	//! starts in the gun comes off them: a kit that says seven magazines fields seven, one loaded.
	protected static void ApplyCountedItemGroup(notnull RK29_ResolvedKit resolved,
		notnull RK29_KitOffer offer, notnull RK29_ResolvedGroup g)
	{
		RK29_KitStruct kit = resolved.m_Kit;
		RK29_KitSetup setup = offer.m_Context.m_Setup;

		array<int> counts = {};
		int overspend;
		RK29_GroupAnswer.ResolveCounts(g, offer.m_aPicks, counts, overspend);
		if (overspend > 0)
			Print(string.Format("[RK29] picks for '%1' spend %2/%3 - using the defaults (%4)",
				g.m_sId, overspend, g.m_iBudget, kit.m_sKitName), LogLevel.WARNING);

		int seated = SeatedRow(offer, g);
		RK29_WeaponLoader loader = setup.LoaderOf(g.m_sOwnerWeapon);
		if (loader && loader.TakesOver(g.m_eLoadedSeat))
			HandToLoader(resolved, offer, g, loader, seated, counts);
		else if (seated >= 0 && counts[seated] > 0)
			counts[seated] = counts[seated] - 1;

		array<ref RK29_WeaponAmmo> ammo = {};
		foreach (int idx, RK29_ResolvedEntry entry : g.m_aEntries)
		{
			if (!entry || counts[idx] <= 0)
				continue;
			RK29_WeaponAmmo row = RowFor(entry, counts[idx], g, setup);
			if (row)
				ammo.Insert(row);
		}

		if (!ammo.IsEmpty())
			RK29_KitCompose.EmitAmmo(kit, ammo, setup);
	}

	//------------------------------------------------------------------------------------------------
	//! Which row of `g` the gun starts loaded from, -1 for none. The selector is shared by every pool
	//! on the chamber, so only the pool that holds the row gives a round up.
	protected static int SeatedRow(notnull RK29_KitOffer offer, notnull RK29_ResolvedGroup g)
	{
		RK29_ResolvedGroup selector = RK29_LoadedChamber.LoadedSiblingOf(offer.m_aGroups, g);
		if (!selector)
			return -1;

		RK29_ResolvedEntry seated = RK29_LoadedChamber.SeatedLoadedEntry(offer.m_aGroups, selector, offer.m_aPicks);
		if (!seated)
			return -1;

		foreach (int idx, RK29_ResolvedEntry candidate : g.m_aEntries)
		{
			if (candidate && candidate.m_sId == seated.m_sId)
				return idx;
		}
		return -1;
	}

	//------------------------------------------------------------------------------------------------
	//! A gun that loads itself: its loader says how many of the picked rounds go in, and its Seat
	//! puts them there. The arithmetic stays here, so a loader can only move rounds the player picked.
	protected static void HandToLoader(notnull RK29_ResolvedKit resolved, notnull RK29_KitOffer offer,
		notnull RK29_ResolvedGroup g, notnull RK29_WeaponLoader loader, int seated, notnull array<int> counts)
	{
		bool underbarrel = g.m_eLoadedSeat == RK29_ELoadedSeat.UNDERBARREL;
		int slot;
		if (!offer.Claims().m_mSlotOfGun.Find(g.m_sOwnerWeapon, slot) || resolved.HasLoaderOrder(slot, underbarrel))
			return;

		RK29_LoadContext load = new RK29_LoadContext();
		load.m_Setup = offer.m_Context.m_Setup;
		load.m_sWeaponId = g.m_sOwnerWeapon;
		load.m_sWeapon = offer.Claims().m_mGuns.Get(slot);
		load.m_eSeat = g.m_eLoadedSeat;
		load.m_Group = g;
		load.m_aCounts = counts;
		load.m_iSeatedEntry = seated;

		array<ref RK29_LoadRun> runs = {};
		int capacity = RK29_LoadOrder.CapacityOf(load.m_sWeapon);
		if (capacity > 0 && RK29_LoadOrder.ReadRuns(g, offer.m_aPicks, runs))
		{
			RK29_ChamberOrders.AddSequenceOrder(resolved, load, runs, capacity, loader, slot, underbarrel);
			return;
		}

		if (!loader.PlanLoad(load) || !counts.IsIndexValid(load.m_iEntry))
			return;

		int rounds = Math.ClampInt(load.m_iRounds, 0, counts[load.m_iEntry]);
		counts[load.m_iEntry] = counts[load.m_iEntry] - rounds;
		RK29_ChamberOrders.AddLoaderOrder(resolved, slot, loader, rounds, underbarrel,
			RK29_ChamberOrders.LoadedRoundOf(load, load.m_iEntry));
	}

	//------------------------------------------------------------------------------------------------
	//! One resolved entry as an emit row, shared by the counted and exclusive paths. The slot comes
	//! from the group for a clothing or garment-attachment group; an equipment entry carries its
	//! own. The maps are not interchangeable - a garment routed to m_mEquipment simply never appears.
	protected static RK29_WeaponAmmo RowFor(notnull RK29_ResolvedEntry entry, int count,
		notnull RK29_ResolvedGroup g, notnull RK29_KitSetup setup)
	{
		RK29_EntryItem item = RK29_EntryItem.Cast(entry.m_Def);
		if (!item)
			return null;

		RK29_WeaponAmmo row = new RK29_WeaponAmmo();
		row.m_sAlias = item.m_sAlias;
		row.m_sPrefab = item.m_sPrefab;
		row.m_sType = item.m_sType;

		RK29_EntryGarment garment = RK29_EntryGarment.Cast(item);
		if (garment)
			row.m_sPrefab = garment.PrefabFor(setup, "");
		row.m_iCount = count;

		RK29_EntryEquipment worn = RK29_EntryEquipment.Cast(entry.m_Def);
		if (worn)
			row.m_sSlot = worn.m_sSlot;

		if (g.m_sWornSlot != "")
		{
			row.m_sSlot = g.m_sWornSlot;
			row.m_bClothing = true;
		}
		else if (g.m_sGarmentSlot != "")
		{
			row.m_sSlot = g.m_sSlotOnGarment;
			row.m_sGarmentSlot = g.m_sGarmentSlot;
		}
		return row;
	}
}
