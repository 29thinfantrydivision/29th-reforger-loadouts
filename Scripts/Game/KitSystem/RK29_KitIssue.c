//------------------------------------------------------------------------------------------------
//! Turns an offer and its picks into the kit that is put on a body.
//------------------------------------------------------------------------------------------------
class RK29_KitIssue
{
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
			row.m_sPrefab = RK29_KitResolve.GarmentPrefabOf(setup, garment);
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

	//============================================================================================
	// Apply
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	//! Lays the offer's resolution over a composed kit. Weapons first (their prefabs decide their
	//! body slots), then item counts, then one attachment order per answered attachment group.
	//!
	//! outLoadedMags: weapon slot index -> the rounds that start in that gun. A list per slot,
	//! because one weapon can seat two (a magazine in the rifle's well and a grenade in its
	//! underbarrel). An empty prefab is the order to empty that muzzle.
	//!
	//! outAttachmentOrders is one channel for everything that goes on a gun - mounts, optics and
	//! Nones alike - keyed on the owner's weapon slot, the same key space outLoadedMags uses.
	//!
	//! Every order carries a seat probe, never mounted and never carried: FindSeatFor answers which
	//! seat this group's contents would take, which is what still points at a seat on a None. A
	//! prefab, not a slot-type string, because one string cannot carry both a group's seat and its
	//! optics identity - the SMAW's MBS sits in RHS's AttachmentMBS, which descends from no optics
	//! class, so a group declaring "AttachmentOptics" could never empty it.
	//!
	//! outPreviewOptic is for the client preview alone - the primary's optics group and nothing
	//! else. Empty means irons.
	static void Apply(notnull RK29_KitStruct kit, notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup,
		notnull map<int, ref array<ref RK29_LoadedPick>> outLoadedMags,
		out array<ref RK29_AttachmentOrder> outAttachmentOrders, out ResourceName outPreviewOptic)
	{
		outAttachmentOrders = {};
		outPreviewOptic = ResourceName.Empty;

		map<string, ResourceName> weaponPrefabs = new map<string, ResourceName>();
		map<string, int> weaponSlots = new map<string, int>();

		ClaimWeaponSlots(kit, groups, picks, setup, weaponPrefabs, weaponSlots);

		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || g.IsWeaponGroup())
				continue;

			// a group owned by a weapon that did not make it into the kit offers nothing
			ResourceName ownerPrefab;
			if (g.m_sOwnerWeapon != "" && !weaponPrefabs.Find(g.m_sOwnerWeapon, ownerPrefab))
				continue;

			// the loaded magazine is neither cargo nor an attachment: no batches, its own channel
			if (g.m_bLoaded)
			{
				RK29_ChamberOrders.ApplyLoadedGroup(kit, g, groups, picks, setup, ownerPrefab, weaponSlots, outLoadedMags);
				continue;
			}

			// nothing issued: the answer rides the kit to RK29_FacePaint.Apply
			if (g.IsFacePaintGroup())
			{
				kit.m_eFacePaint = RK29_GroupAnswer.FacePaintAnswer(g, picks);
				continue;
			}

			if (g.IsSpecialtyGroup())
			{
				RK29_EntrySpecialty taken = RK29_EntrySpecialty.Cast(RK29_GroupAnswer.ExclusiveAnswer(g, picks).m_Def);
				RK29_KitCompose.AddTraits(taken.m_Kit.m_Specialty, kit);
				continue;
			}

			// a gear set or variant pick issues nothing: the set's own item groups do
			if (g.IsGearSetGroup())
				continue;

			if (g.IsAttachmentGroup())
			{
				// several groups can speak for one gun's seat (a 1x tier and a magnified tier), so
				// they are read as competing answers: a tier naming an attachment takes the seat, a
				// tier deliberately set to None empties it, and a tier with no pick at all must say
				// nothing - otherwise the tier listed last silently unseats the one before it.
				RK29_AttachmentOrder order = RK29_AttachmentOrders.AttachmentOrderFor(kit, g, picks, setup, ownerPrefab, weaponSlots);
				if (order)
				{
					outAttachmentOrders.Insert(order);

					// a named answer wins: each optics tier over one seat emits an order, and a
					// tier answering None says nothing about what another tier mounted. Mirrors the
					// apply pass, which runs every clear before any mount
					if (g.m_bIsOpticsPoint && order.m_iOwnerSlot == 0
						&& order.m_sPrefab != ResourceName.Empty)
						outPreviewOptic = order.m_sPrefab;
				}
				continue;
			}
			ApplyItemGroup(kit, g, groups, picks, setup, ownerPrefab, weaponSlots, outLoadedMags);
		}

		string side = kit.m_sFactionKey;
		string role;
		RK29_SideKit sideKit = setup.FindKit(kit.m_sKitName);
		if (sideKit)
		{
			side = sideKit.m_sSideFactionKey;
			role = RK29_KitTags.RoleOf(sideKit);
		}
		RK29_TagsOff withheld = new RK29_TagsOff();
		RK29_KitTags.CollectOff(setup, side, role, withheld);
		RK29_AttachmentOrders.ClearBarredFittedParts(kit, groups, setup, weaponSlots, withheld, outAttachmentOrders);
		if (!withheld.IsEmpty())
			ClearWithheldGarmentParts(kit, setup, side, withheld);
		RK29_ChamberOrders.ClearUnfedMuzzles(groups, weaponPrefabs, weaponSlots, setup, outLoadedMags);

		// Nothing is deducted from the kit's cargo for a mounted attachment: no kit authors an
		// attachment as cargo, so the attachment group is the only source of one.
	}

	//------------------------------------------------------------------------------------------------
	//! Every weapon group's pick into a body slot, plus the two maps the rest of Apply binds by:
	//! weapon id -> prefab, weapon id -> claimed slot. Also dresses the kit (m_mWeapons, the primary,
	//! the chosen weapon's blocks), which is why it is not a call to BuildWeaponSlotMap - see the
	//! note there.
	protected static void ClaimWeaponSlots(notnull RK29_KitStruct kit,
		notnull array<ref RK29_ResolvedGroup> groups, array<ref RK29_ChoicePick> picks,
		notnull RK29_KitSetup setup, notnull map<string, ResourceName> outWeaponPrefabs,
		notnull map<string, int> outWeaponSlots)
	{
		array<int> claimed = {};

		foreach (RK29_ResolvedGroup wg : groups)
		{
			if (!wg || !wg.IsWeaponGroup())
				continue;

			RK29_ResolvedEntry chosen = RK29_GroupAnswer.ExclusiveAnswer(wg, picks);
			if (!chosen)
				continue;
			RK29_EntryWeapon weaponEntry = RK29_EntryWeapon.Cast(chosen.m_Def);
			if (!weaponEntry)
				continue;

			ResourceName prefab = RK29_KitResolve.WeaponPrefabOfId(setup, weaponEntry.m_sWeapon);
			if (prefab == ResourceName.Empty)
				continue;

			int slot = RK29_WeaponClaims.ClaimSlot(prefab, claimed);
			if (slot < 0)
			{
				Print(string.Format("[RK29] config ERROR - no free weapon slot for '%1' (%2)",
					weaponEntry.m_sWeapon, kit.m_sKitName), LogLevel.ERROR);
				continue;
			}

			kit.m_mWeapons.Set(slot, prefab);
			if (slot == 0)
				kit.m_sPrimaryWeapon = prefab;
			outWeaponPrefabs.Set(weaponEntry.m_sWeapon, prefab);

			// First claim wins: two groups may offer the same weapon id and each claim a slot, but
			// everything binding by weapon id can only mean one of them - letting the second
			// overwrite would move that gun's orders and loaded rounds onto the other body slot
			if (outWeaponSlots.Contains(weaponEntry.m_sWeapon))
			{
				Print(string.Format("[RK29] weapon id '%1' is claimed by more than one group"
					+ " (%2) - attachment orders and loaded-round picks bind to the first claim. The"
					+ " second claim is in no weaponSlots entry, so ClearUnfedMuzzles never clears that"
					+ " gun's chamber and AttachmentOrderFor drops its orders",
					weaponEntry.m_sWeapon, kit.m_sKitName), LogLevel.WARNING);
			}
			else
			{
				outWeaponSlots.Set(weaponEntry.m_sWeapon, slot);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ClearWithheldGarmentParts(notnull RK29_KitStruct kit, notnull RK29_KitSetup setup,
		string factionKey, notnull RK29_TagsOff withheld)
	{
		foreach (string wornSlot, ResourceName garment : kit.m_mClothing)
		{
			array<string> slots = RK29_GarmentFacts.EnabledClothSlotsOf(garment);
			foreach (string slotName : slots)
			{
				string key = RK29_KitStruct.GarmentSlotKey(wornSlot, slotName);
				if (kit.m_mGarmentAttachments.Contains(key))
					continue;
				ResourceName part = RK29_GarmentFacts.GarmentSlotPart(garment, slotName);
				if (RK29_GroupResolver.IsGarmentPartWithheld(setup, slotName, part, factionKey, withheld))
					kit.m_mGarmentAttachments.Set(key, ResourceName.Empty);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One item group -> batches, through EmitAmmo so alias and prefab resolution and container
	//! preferences stay one code path. Two shapes: an EXCLUSIVE item group is answered with one
	//! entry, and the counted path would emit nothing for it (an exclusive entry authors no default,
	//! so every count resolves to zero).
	static void ApplyItemGroup(notnull RK29_KitStruct kit, notnull RK29_ResolvedGroup g,
		notnull array<ref RK29_ResolvedGroup> groups, array<ref RK29_ChoicePick> picks,
		notnull RK29_KitSetup setup, ResourceName ownerPrefab,
		notnull map<string, int> weaponSlots, notnull map<int, ref array<ref RK29_LoadedPick>> outLoadedMags)
	{
		if (g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
			ApplyExclusiveItemGroup(kit, g, picks, setup);
		else
			ApplyCountedItemGroup(kit, g, groups, picks, setup, ownerPrefab, weaponSlots, outLoadedMags);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ApplyExclusiveItemGroup(notnull RK29_KitStruct kit,
		notnull RK29_ResolvedGroup g, array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup)
	{
		RK29_ResolvedEntry chosen = RK29_GroupAnswer.ExclusiveAnswer(g, picks);
		if (!chosen)
		{
			// None on a worn slot is a decision, not an absence: the slot is cleared, or the body
			// prefab's own garment would stay on under a picker that says None
			if (g.m_sWornSlot != "")
				kit.m_mClothing.Remove(g.m_sWornSlot);
			return;
		}

		RK29_WeaponAmmo one = RowFor(chosen, 1, g, setup);
		if (!one)
			return;

		array<ref RK29_WeaponAmmo> single = {};
		single.Insert(one);
		RK29_KitCompose.EmitAmmo(kit, single, setup);
	}

	//------------------------------------------------------------------------------------------------
	//! A COUNTED or BUDGETED group's per-entry counts, issued as batches. Takes the whole offer
	//! because a group with a loaded-magazine sibling states totals: the seated magazine comes off
	//! the cargo count here, when one is seated at all. A gun with its own loader takes its rounds
	//! off the count here too, and its order joins outLoadedMags for its Seat to carry out.
	protected static void ApplyCountedItemGroup(notnull RK29_KitStruct kit,
		notnull RK29_ResolvedGroup g, notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, ResourceName ownerPrefab,
		notnull map<string, int> weaponSlots, notnull map<int, ref array<ref RK29_LoadedPick>> outLoadedMags)
	{
		array<int> counts = {};
		int overspend;
		RK29_GroupAnswer.ResolveCounts(g, picks, counts, overspend);
		if (overspend > 0)
			Print(string.Format("[RK29] picks for '%1' spend %2/%3 - using the defaults (%4)",
				g.m_sId, overspend, g.m_iBudget, kit.m_sKitName), LogLevel.WARNING);

		// the magazine in the gun is spent from this group, never added on top: a kit that says
		// seven magazines fields seven, one of them loaded. Read after the budget fallback inside
		// ResolveCounts, so the player is held to the total they asked for. The selector is shared
		// by every pool on this chamber; the loop below deducts only when the seated row is ours,
		// so one round leaves one pool. A chamber the gun's loader takes over gives up the loader's
		// rounds below instead, so nothing comes off here; the mark is only remembered for it
		RK29_WeaponLoader loader = RK29_KitResolve.LoaderOf(setup, g.m_sOwnerWeapon);
		bool loaderOwned = loader && loader.TakesOver(g.m_eLoadedSeat);
		int seatedIdx = -1;
		RK29_ResolvedGroup loadedGroup = RK29_LoadedChamber.LoadedSiblingOf(groups, g);
		if (loadedGroup)
		{
			RK29_ResolvedEntry seated = RK29_LoadedChamber.SeatedLoadedEntry(groups, loadedGroup, picks);
			if (seated)
			{
				foreach (int candidateIdx, RK29_ResolvedEntry candidate : g.m_aEntries)
				{
					if (candidate && candidate.m_sId == seated.m_sId)
					{
						seatedIdx = candidateIdx;
						break;
					}
				}
			}

			// a row the player took none of gives up nothing - an authored empty chamber - and the
			// guard also keeps the count off -1 with no spares to spend
			if (!loaderOwned && seatedIdx >= 0 && counts[seatedIdx] > 0)
				counts[seatedIdx] = counts[seatedIdx] - 1;
		}

		bool underbarrel = g.m_eLoadedSeat == RK29_ELoadedSeat.UNDERBARREL;
		int loaderSlot;
		if (loaderOwned && weaponSlots.Find(g.m_sOwnerWeapon, loaderSlot)
			&& !RK29_ChamberOrders.HasLoaderOrder(outLoadedMags, loaderSlot, underbarrel))
		{
			RK29_LoadContext ctx = new RK29_LoadContext();
			ctx.m_Setup = setup;
			ctx.m_sWeaponId = g.m_sOwnerWeapon;
			ctx.m_sWeapon = ownerPrefab;
			ctx.m_eSeat = g.m_eLoadedSeat;
			ctx.m_Group = g;
			ctx.m_aCounts = counts;
			ctx.m_iSeatedEntry = seatedIdx;

			// the core does the arithmetic: a loader can only move rounds the player picked
			array<ref RK29_LoadRun> runs = {};
			int capacity = RK29_LoadOrder.CapacityOf(ownerPrefab);
			if (capacity > 0 && RK29_LoadOrder.ReadRuns(g, picks, runs))
			{
				RK29_ChamberOrders.AddSequenceOrder(kit, ctx, runs, capacity, loader, loaderSlot, underbarrel, outLoadedMags);
			}
			else if (loader.PlanLoad(ctx) && counts.IsIndexValid(ctx.m_iEntry))
			{
				int rounds = Math.ClampInt(ctx.m_iRounds, 0, counts[ctx.m_iEntry]);
				counts[ctx.m_iEntry] = counts[ctx.m_iEntry] - rounds;

				// the round the loader's Seat reads its type off; empty when it cannot resolve
				ResourceName round = RK29_ChamberOrders.LoadedRoundOf(kit, ctx, ctx.m_iEntry);
				RK29_ChamberOrders.AddLoaderOrder(outLoadedMags, loaderSlot, loader, rounds, underbarrel, round);
			}
		}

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
}
