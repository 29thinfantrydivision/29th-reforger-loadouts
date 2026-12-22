//------------------------------------------------------------------------------------------------
//! Rules out garments that cannot be worn together, and the parts that ride on them.
//------------------------------------------------------------------------------------------------
class RK29_WornBlocks
{
	//------------------------------------------------------------------------------------------------
	//! A garment attachment is refused by the garment, not by an exclusion: RHS night vision seats only in
	//! a helmet whose cloth-node NVG slot is enabled, and the vanilla PASGT under RHS declares it
	//! off. Asked of the picked garment's prefab, so it follows the hat pick on every rebuild, and
	//! marked rather than removed like every other legality block. Before the late exclusions, so a row
	//! the garment refuses cannot satisfy one. The culprit named is the garment answer itself - the
	//! row the player can go and change; no answer at all (None, or no group dressing the slot)
	//! leaves the entry empty and the menu says what is needed instead.
	static void EnforceGarmentSlots(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, string factionKey,
		notnull RK29_TagsOff withheld)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.IsGarmentAttachmentGroup())
				continue;

			string hostId, wornId;
			bool offered;
			ResourceName garment;
			RK29_ResolvedGroup host = FindWornSlotGroup(groups, g.m_sGarmentSlot);
			if (host)
			{
				hostId = host.m_sId;
				RK29_ResolvedEntry worn = RK29_GroupAnswer.ExclusiveAnswer(host, picks);
				if (worn)
				{
					wornId = worn.m_sId;
					garment = RK29_KitResolve.ResolveItemPrefabFor(RK29_EntryItem.Cast(worn.m_Def), factionKey, setup);
					offered = RK29_GarmentFacts.GarmentOffersSlot(garment, g.m_sSlotOnGarment);
				}
			}
			if (offered)
			{
				ResourceName part = RK29_GarmentFacts.GarmentSlotPart(garment, g.m_sSlotOnGarment);
				if (!RK29_GroupResolver.IsGarmentPartWithheld(setup, g.m_sSlotOnGarment, part, factionKey, withheld))
					OfferGarmentPart(g, part, setup, factionKey);
				continue;
			}

			foreach (RK29_ResolvedEntry entry : g.m_aEntries)
			{
				if (!entry || entry.m_bBlocked)
					continue;
				entry.m_bBlocked = true;
				entry.m_bBlockedMissing = true;
				entry.m_sBlockedGroup = hostId;
				entry.m_sBlockedEntry = wornId;
				entry.m_bByRule = false;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	static void EnforceWornAreas(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, string factionKey)
	{
		array<RK29_ResolvedGroup> worn = {};
		foreach (RK29_ResolvedGroup candidate : groups)
		{
			if (candidate && candidate.IsClothingGroup())
				worn.Insert(candidate);
		}
		if (worn.Count() < 2)
			return;

		foreach (RK29_ResolvedGroup host : worn)
		{
			foreach (RK29_ResolvedEntry offered : host.m_aEntries)
			{
				if (!offered || offered.m_bBlocked)
					continue;
				array<string> bars = RK29_GarmentFacts.BarredAreasOf(RK29_KitResolve.WornPrefabOf(offered, factionKey, setup));
				RK29_ResolvedGroup emptied = WornGroupEmptiedBy(worn, host, bars, factionKey, setup);
				if (emptied)
					RK29_KitResolve.BlockWorn(offered, emptied, null);
			}
		}

		array<RK29_ResolvedGroup> order = {};
		foreach (RK29_ResolvedGroup barring : worn)
		{
			if (HoldsBarringGarment(barring, factionKey, setup))
				order.Insert(barring);
		}
		foreach (RK29_ResolvedGroup plain : worn)
		{
			if (!order.Contains(plain))
				order.Insert(plain);
		}

		array<RK29_ResolvedGroup> settledGroups = {};
		array<RK29_ResolvedEntry> settled = {};
		foreach (RK29_ResolvedGroup g : order)
		{
			RK29_ResolvedEntry answer = RK29_GroupAnswer.ExclusiveAnswer(g, picks);
			while (answer)
			{
				int clash = SettledClash(answer, settled, factionKey, setup);
				if (clash < 0)
					break;
				RK29_KitResolve.BlockWorn(answer, settledGroups[clash], settled[clash]);
				answer = RK29_GroupAnswer.ExclusiveAnswer(g, picks);
			}
			if (!answer)
				continue;

			settledGroups.Insert(g);
			settled.Insert(answer);

			array<string> barred = RK29_GarmentFacts.BarredAreasOf(RK29_KitResolve.WornPrefabOf(answer, factionKey, setup));
			if (barred.IsEmpty())
				continue;

			foreach (RK29_ResolvedGroup other : order)
			{
				if (other == g || settledGroups.Contains(other))
					continue;
				foreach (RK29_ResolvedEntry e : other.m_aEntries)
				{
					if (e && !e.m_bBlocked && RK29_GarmentFacts.AreaBarred(barred,
						RK29_GarmentFacts.WornAreaOf(RK29_KitResolve.WornPrefabOf(e, factionKey, setup))))
						RK29_KitResolve.BlockWorn(e, g, answer);
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HoldsBarringGarment(notnull RK29_ResolvedGroup g, string factionKey,
		notnull RK29_KitSetup setup)
	{
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (e && !RK29_GarmentFacts.BarredAreasOf(RK29_KitResolve.WornPrefabOf(e, factionKey, setup)).IsEmpty())
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static int SettledClash(notnull RK29_ResolvedEntry answer,
		notnull array<RK29_ResolvedEntry> settled, string factionKey, notnull RK29_KitSetup setup)
	{
		ResourceName prefab = RK29_KitResolve.WornPrefabOf(answer, factionKey, setup);
		foreach (int i, RK29_ResolvedEntry worn : settled)
		{
			if (RK29_GarmentFacts.WornClash(prefab, RK29_KitResolve.WornPrefabOf(worn, factionKey, setup)))
				return i;
		}
		return -1;
	}

	//------------------------------------------------------------------------------------------------
	static RK29_ResolvedGroup WornGroupEmptiedBy(notnull array<RK29_ResolvedGroup> worn,
		RK29_ResolvedGroup host, notnull array<string> barred, string factionKey,
		notnull RK29_KitSetup setup)
	{
		if (barred.IsEmpty())
			return null;

		foreach (RK29_ResolvedGroup g : worn)
		{
			if (g == host || g.NoneAllowed())
				continue;

			int open = 0;
			bool kept = false;
			foreach (RK29_ResolvedEntry e : g.m_aEntries)
			{
				if (!e || e.m_bBlocked)
					continue;
				open++;
				if (!RK29_GarmentFacts.AreaBarred(barred,
					RK29_GarmentFacts.WornAreaOf(RK29_KitResolve.WornPrefabOf(e, factionKey, setup))))
				{
					kept = true;
					break;
				}
			}
			if (open > 0 && !kept)
				return g;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static void OfferGarmentPart(notnull RK29_ResolvedGroup group, ResourceName part,
		notnull RK29_KitSetup setup, string factionKey)
	{
		if (part == ResourceName.Empty)
			return;

		group.m_bAllowEmpty = false;

		RK29_ResolvedEntry standard;
		foreach (RK29_ResolvedEntry e : group.m_aEntries)
		{
			if (!e)
				continue;
			RK29_EntryItem item = RK29_EntryItem.Cast(e.m_Def);
			if (item && RK29_Prefabs.SamePrefab(
				RK29_KitResolve.ResolveItemPrefabFor(item, factionKey, setup), part))
				standard = e;
		}

		if (!standard)
		{
			RK29_EntryItem made = new RK29_EntryItem();
			made.m_sId = RK29_KitResolve.STANDARD_ENTRY;
			made.m_bEnabled = true;
			made.m_sPrefab = part;
			standard = RK29_KitResolve.ResolveEntry(made);
			group.m_aEntries.InsertAt(standard, 0);
		}

		RK29_KitResolve.StartOnStandard(group, standard);
	}

	//------------------------------------------------------------------------------------------------
	//! The clothing group dressing that loadout slot, or null.
	protected static RK29_ResolvedGroup FindWornSlotGroup(notnull array<ref RK29_ResolvedGroup> groups,
		string slot)
	{
		if (slot == "")
			return null;
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (g && g.IsClothingGroup() && g.m_sWornSlot == slot)
				return g;
		}
		return null;
	}
}
