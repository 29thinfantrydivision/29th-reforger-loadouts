//------------------------------------------------------------------------------------------------
//! Choice resolution: expands a kit's offered choice groups - the composition's plus whatever
//! the chosen weapons bring, with override applied - then lays validated picks (or the authored
//! defaults) over a composed kit. BuildOffer's pass order is load-bearing; read its note before
//! moving anything. Picks travel the wire as "group=entry:count;group=entry;group=".
//------------------------------------------------------------------------------------------------
class RK29_KitResolve
{
	//! The sanity ceiling that cannot be forgotten in config: no request, however built, turns into
	//! an absurd number of entities. Config is exactly where a cap gets omitted.
	static const int COUNT_HARD_CEILING = 100;

	//! An unset m_iMax implies "about what this row already carries" - never unlimited. Two is the
	//! ratio the config itself uses where a cap is stated (the rifle ball row is 2/6/12).
	protected static const int COUNT_IMPLIED_FACTOR = 2;

	//! ...but a row with no default and no min would imply zero and become untakeable, which is a
	//! silent gear loss. Optional extras (the RPG's PG-7VL/VR rows) need this usable floor.
	protected static const int COUNT_IMPLIED_FLOOR = 4;

	//------------------------------------------------------------------------------------------------
	static void AppendGroupIds(notnull array<ref RK29_ResolvedGroup> groups, int from,
		notnull array<string> outIds)
	{
		for (int i = from; i < groups.Count(); i++)
		{
			RK29_ResolvedGroup g = groups[i];
			if (g && g.m_sId != "" && !outIds.Contains(g.m_sId))
				outIds.Insert(g.m_sId);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Parked authoring resolves as if never written, and silently - a deliberately switched-off
	//! group is not the missing reference a config complaint is about.
	static bool IsParked(RK29_ChoiceGroup def)
	{
		if (!def)
			return false;
		return !def.m_bEnabled;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsEntryParked(RK29_ChoiceEntryBase e)
	{
		if (!e)
			return false;
		return !e.m_bEnabled;
	}

	//------------------------------------------------------------------------------------------------
	//! The prefab an entry issues, by the same precedence the emit path uses, or empty wherever
	//! that cannot be told here. Silent throughout: an unknown weapon or attachment id is
	//! complained about by the pass that reads it, not twice.
	static ResourceName EntryPrefabOf(notnull RK29_ChoiceEntryBase e, string factionKey,
		notnull RK29_KitSetup setup)
	{
		RK29_EntryWeapon weapon = RK29_EntryWeapon.Cast(e);
		if (weapon)
		{
			// asked first because WeaponPrefabOfId complains about an unknown id
			if (!setup.FindWeaponDef(weapon.m_sWeapon))
				return ResourceName.Empty;
			return WeaponPrefabOfId(setup, weapon.m_sWeapon);
		}

		RK29_EntryAttachment att = RK29_EntryAttachment.Cast(e);
		if (att)
		{
			RK29_AttachmentDef adef = setup.FindAttachmentDef(att.m_sAttachment);
			if (!adef)
				return ResourceName.Empty;
			return adef.m_sPrefab;
		}

		RK29_EntryGarment garment = RK29_EntryGarment.Cast(e);
		if (garment)
			return GarmentPrefabOf(setup, garment);

		RK29_EntryItem item = RK29_EntryItem.Cast(e);
		if (!item)
			return ResourceName.Empty;

		return ResolveItemPrefabFor(item, factionKey, setup);
	}

	//------------------------------------------------------------------------------------------------
	//! A group that lost every entry to unloaded content or an off tag resolves as if parked: not
	//! offered. Only the shed ones - an authored entry-less group (the worn slot that exists
	//! to go empty) keeps its meaning.
	static bool IsWhollyShed(notnull RK29_ResolvedGroup g)
	{
		return g.m_bShed && g.m_aEntries.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	static bool HasFlaggedDefault(notnull RK29_ResolvedGroup g)
	{
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (e && e.m_bDefault)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static bool CanOfferNone(notnull RK29_ResolvedGroup g)
	{
		return g.m_eKind == RK29_EChoiceKind.EXCLUSIVE && !g.IsGearSetGroup();
	}

	//------------------------------------------------------------------------------------------------
	static string LoadOf(RK29_KitComposition comp)
	{
		if (!comp || comp.m_sAmmoLoad == "")
			return RK29_AmmoCell.NORMAL;
		return comp.m_sAmmoLoad;
	}

	//------------------------------------------------------------------------------------------------
	static ResourceName WornPrefabOf(notnull RK29_ResolvedEntry e, string factionKey,
		notnull RK29_KitSetup setup)
	{
		return ResolveItemPrefabFor(RK29_EntryItem.Cast(e.m_Def), factionKey, setup);
	}

	//------------------------------------------------------------------------------------------------
	static void BlockWorn(notnull RK29_ResolvedEntry victim,
		notnull RK29_ResolvedGroup source, RK29_ResolvedEntry culprit)
	{
		victim.m_bBlocked = true;
		victim.m_bBlockedMissing = false;
		victim.m_sBlockedGroup = source.m_sId;
		victim.m_sBlockedEntry = "";
		if (culprit)
			victim.m_sBlockedEntry = culprit.m_sId;
		victim.m_bByRule = false;
	}

	//------------------------------------------------------------------------------------------------
	//! Where the list would start bare, the part that comes on it stands in.
	static void StartOnStandard(notnull RK29_ResolvedGroup group,
		notnull RK29_ResolvedEntry standard)
	{
		int bare = group.m_aDefaultList.Find(NONE_ENTRY);
		if (bare >= 0)
			group.m_aDefaultList.Set(bare, standard.m_sId);

		if (!HasFlaggedDefault(group))
			standard.m_bDefault = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether one mount type sits in the seat this group speaks for. Both directions, because
	//! either side may be the broader type (AttachmentOpticsRIS1913Short vs ...Medium on one rail).
	//! RK29_ResolvedGroup.SharesSeatWith is this run over another group's seats - one body.
	static bool SharesSeatWithType(notnull RK29_ResolvedGroup g, string mountedType)
	{
		foreach (string seat : g.m_aSeatTypes)
		{
			if (RK29_KitCompose.MountFits(seat, mountedType)
				|| RK29_KitCompose.MountFits(mountedType, seat))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static bool HoldsOneAnswer(notnull RK29_ResolvedGroup g)
	{
		return g.m_eKind == RK29_EChoiceKind.EXCLUSIVE || g.IsWeaponGroup();
	}

	//! Reserved entry id addressing a group's None answer from an exclusion - "<group>/none". No
	//! resolved entry ever carries it: None is not a row in m_aEntries, so a block against it sets
	//! RK29_ResolvedGroup.m_bNoneBlocked instead. Note the near-miss spelling: "optics_none" is a
	//! GROUP id (an entry-less placeholder substituted in to deny a seat), one character of
	//! punctuation from "optics/none", which is this. The lint refuses the id on a group that
	//! allows no None, so a typo cannot read as a working rule.
	static const string NONE_ENTRY = "none";

	//! The word in RK29_KitSetup.m_aSectionOrder that stands for the gun tiles.
	static const string GUN_SECTIONS = "guns";

	//! Added to the place of what sits above the guns: past RK29_MenuTileColumn.WEAPON_BAND.
	protected static const int ABOVE_GUNS = -100;

	//! Entry id of a gun's own part where its list does not name that part itself.
	static const string STANDARD_ENTRY = "standard";

	//------------------------------------------------------------------------------------------------
	//! The variant pick a set synthesizes is addressed by the set's id; its own groups carry the ids
	//! their author wrote, and only an unnamed one falls back to "<set>_items". Stated here only;
	//! the lint and the menu ask these.
	static const string GEAR_SET_VARIANT_SUFFIX = "_variant";
	static const string GEAR_SET_ITEMS_SUFFIX = "_items";

	//------------------------------------------------------------------------------------------------
	static string GearSetVariantIdOf(string setId)
	{
		return setId + GEAR_SET_VARIANT_SUFFIX;
	}

	//------------------------------------------------------------------------------------------------
	//! The id one element of a set's group list is offered under: the catalog id a reference names,
	//! else the authored id, else the fallback.
	static string GearSetGroupIdOf(string setId, notnull RK29_ItemGroup authored)
	{
		string refId = authored.RefId();
		if (refId != "")
			return refId;
		if (authored.m_sId != "")
			return authored.m_sId;
		return setId + GEAR_SET_ITEMS_SUFFIX;
	}

	//------------------------------------------------------------------------------------------------
	//! Appends the ids of every group a set brings, read off the definition rather than the offer:
	//! a group the picked variant took away is not offered, and its pick must still go.
	//! Without the variant id it names only what a variant governs, which is what a variant switch
	//! clears.
	static void GearSetGroupIdsOf(notnull RK29_EntryGearSet gearSet, notnull array<string> outIds,
		bool withVariant = true)
	{
		if (gearSet.m_sId == "")
			return;

		if (withVariant)
			outIds.Insert(GearSetVariantIdOf(gearSet.m_sId));

		if (!gearSet.m_aGroups)
			return;

		foreach (RK29_ItemGroup authored : gearSet.m_aGroups)
		{
			if (!authored)
				continue;
			string id = GearSetGroupIdOf(gearSet.m_sId, authored);
			if (!outIds.Contains(id))
				outIds.Insert(id);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The gun's own loader, or null for the standard loading steps (and for an ownerless group).
	static RK29_WeaponLoader LoaderOf(notnull RK29_KitSetup setup, string weaponId)
	{
		RK29_WeaponDef def = setup.FindWeaponDef(weaponId);
		if (!def)
			return null;
		return def.m_Loader;
	}

	//------------------------------------------------------------------------------------------------
	//! The one place this is decided - the menu's badge and the HUD's magnified tally both ask here.
	//! The catalog's m_bMagnified read through the point's exemption: an exempt point answers no
	//! whatever it wears.
	static bool IsMagnifiedEntry(notnull RK29_KitSetup setup, notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e)
	{
		if (g.m_bMagnifiedExempt)
			return false;

		RK29_AttachmentDef def = AttachmentDefOf(setup, e);
		if (!def)
			return false;
		return def.m_bMagnified;
	}

	//------------------------------------------------------------------------------------------------
	//! By payload id first, entry id only where the payload names nothing: reading the entry id
	//! alone misses an entry authoring an explicit m_sId, and an undefined scope reads as
	//! unmagnified. Null for an entry that is not an attachment.
	static RK29_AttachmentDef AttachmentDefOf(notnull RK29_KitSetup setup, notnull RK29_ResolvedEntry e)
	{
		RK29_EntryAttachment att = RK29_EntryAttachment.Cast(e.m_Def);
		if (!att)
			return null;

		if (att.m_sAttachment != "")
			return setup.FindAttachmentDef(att.m_sAttachment);
		return setup.FindAttachmentDef(e.m_sId);
	}

	//------------------------------------------------------------------------------------------------
	static ResourceName GarmentPrefabOf(notnull RK29_KitSetup setup, notnull RK29_EntryGarment garment)
	{
		RK29_GarmentDef def = setup.FindGarmentDef(garment.m_sGarment);
		if (!def)
			return ResourceName.Empty;

		return def.m_sPrefab;
	}

	//------------------------------------------------------------------------------------------------
	static ref array<string> s_aComplained = {};

	//------------------------------------------------------------------------------------------------
	//! Printed once a session: BuildOffer runs on every pick the menu takes. The message is the key,
	//! so include whatever distinguishes one instance of a fault from another.
	static void ComplainOnce(string message, LogLevel level)
	{
		if (s_aComplained.Contains(message))
			return;

		s_aComplained.Insert(message);
		Print(message, level);
	}

	//------------------------------------------------------------------------------------------------
	static RK29_ResolvedGroup FindGroup(notnull array<ref RK29_ResolvedGroup> groups, string id)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (g && g.m_sId == id)
				return g;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! The one place the authored group class is read; the type it establishes is what every
	//! consumer downstream reads instead of guessing from the entries. The fallthrough is a bare
	//! RK29_ChoiceGroup, left at the inert reading (EXCLUSIVE, no budget, no seat) - unauthorable
	//! now that every list that holds groups is typed to a concrete subclass.
	static void CopyGroupShape(notnull RK29_ChoiceGroup def, notnull RK29_ResolvedGroup g)
	{
		RK29_ItemGroup itemDef = RK29_ItemGroup.Cast(def);
		RK29_AttachmentGroup attDef = RK29_AttachmentGroup.Cast(def);
		if (itemDef)
		{
			g.m_eGroupType = RK29_EGroupType.ITEM;

			// a clothing group is an item group and casts as one, so take the narrower reading first
			RK29_SlotClothes wornDef = RK29_SlotClothes.Cast(def);
			if (wornDef)
			{
				g.m_eGroupType = RK29_EGroupType.CLOTHING;
				g.m_sWornSlot = wornDef.m_sId;
				g.m_aIncludedGroups.Copy(wornDef.m_aTypes);
			}
			// likewise a garment-attachment group; a sibling of the clothing class, never both
			RK29_GarmentAttachmentGroup onDef = RK29_GarmentAttachmentGroup.Cast(def);
			if (onDef)
			{
				g.m_eGroupType = RK29_EGroupType.GARMENT_ATTACHMENT;
				g.m_sGarmentSlot = onDef.m_sGarmentSlot;
				g.m_sSlotOnGarment = onDef.m_sSlot;
				g.m_bSignpostInLoadout = onDef.m_bSignpostInLoadout;
				if (onDef.m_aTypes)
					g.m_aIncludedGroups.Copy(onDef.m_aTypes);
			}
			g.m_eKind = itemDef.m_eKind;
			g.m_iBudget = itemDef.m_iBudget;
			g.m_iBudgetMin = itemDef.m_iBudgetMin;
			ClampBudgetMin(g);
			// the seat is not copied - DeriveGroupLoadedSeat derives it once the entries are known
			return;
		}

		if (attDef)
		{
			g.m_eGroupType = RK29_EGroupType.ATTACHMENT;
			g.m_bIsOpticsPoint = attDef.m_bIsOpticsPoint;
			g.m_bMagnifiedExempt = attDef.m_bMagnifiedExempt;
			return;
		}

		if (RK29_FacePaintGroup.Cast(def))
		{
			g.m_eGroupType = RK29_EGroupType.FACE_PAINT;
			return;
		}

		// EXCLUSIVE with no None - the zero values - so the type is all a gear set group copies
		if (RK29_GearSetGroup.Cast(def))
		{
			g.m_eGroupType = RK29_EGroupType.GEAR_SET;
			return;
		}

		RK29_SlotGuns slotDef = RK29_SlotGuns.Cast(def);
		if (slotDef)
		{
			g.m_eGroupType = RK29_EGroupType.WEAPON;
			g.m_aAttachmentKinds.Copy(slotDef.m_aAttachments);
		}
	}

	//------------------------------------------------------------------------------------------------
	static RK29_ResolvedEntry ResolveEntry(notnull RK29_ChoiceEntryBase def)
	{
		RK29_ResolvedEntry e = new RK29_ResolvedEntry();
		e.m_sId = EntryIdOf(def);
		e.m_Def = def;

		RK29_SlotGarment worn = RK29_SlotGarment.Cast(def);
		if (worn)
			e.m_sFromGroup = worn.m_sFromType;

		RK29_EntryItem item = RK29_EntryItem.Cast(def);
		if (item)
		{
			e.m_iMin = item.m_iMin;
			e.m_iDefault = item.m_iDefault;
			e.m_iMax = item.m_iMax;
			e.m_iCost = item.m_iCost;
			if (e.m_iCost < 1)
				e.m_iCost = 1;
		}
		return e;
	}

	//------------------------------------------------------------------------------------------------
	//! An empty list is "everybody", not "nobody". A list rather than one key because factions
	//! overlap: a rifle two factions field is one entry naming both, not a copy per faction.
	static bool EntryServesFaction(notnull RK29_ChoiceEntryBase e, string factionKey)
	{
		if (!e.m_aFactionKeys || e.m_aFactionKeys.IsEmpty())
			return true;

		return e.m_aFactionKeys.Contains(factionKey);
	}

	//------------------------------------------------------------------------------------------------
	//! Whether two entries could ever reach the same kit - what separates a genuine duplicate id
	//! from a faction pair (one list stating "smoke" twice, once per faction). Either list empty
	//! answers to everyone and so overlaps with anything.
	static bool FactionsOverlap(notnull RK29_ChoiceEntryBase a, notnull RK29_ChoiceEntryBase b)
	{
		if (!a.m_aFactionKeys || a.m_aFactionKeys.IsEmpty())
			return true;
		if (!b.m_aFactionKeys || b.m_aFactionKeys.IsEmpty())
			return true;

		foreach (string key : a.m_aFactionKeys)
		{
			if (b.m_aFactionKeys.Contains(key))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Where a group sits among the sections: 0 right under the guns, which is also where a group
	//! the list does not name goes. Positive sinks, negative is above the guns.
	static int PlaceOf(notnull RK29_KitSetup setup, string groupId)
	{
		if (!setup.m_aSectionOrder)
			return 0;

		int at = setup.m_aSectionOrder.Find(groupId);
		if (at < 0)
			return 0;

		int place = at - setup.m_aSectionOrder.Find(GUN_SECTIONS);
		if (place < 0)
			place += ABOVE_GUNS;
		return place;
	}

	//------------------------------------------------------------------------------------------------
	//! Donor rows after the others, both keeping the order they arrived in. The one place that rule
	//! is held, for every list and every sort. The rest of the sorting is the menu's, as it draws
	//! (RK29_MenuDetailPanel.CollectRows): names differ per language and the other sorts read
	//! prefabs, while this order has to be the same on the server and every client.
	static void PutDonorsLast(notnull RK29_ResolvedGroup g)
	{
		array<ref RK29_ResolvedEntry> donors = {};
		for (int i = g.m_aEntries.Count() - 1; i >= 0; i--)
		{
			RK29_ResolvedEntry e = g.m_aEntries[i];
			if (!e || !e.m_Def || !e.m_Def.m_bDonorOnly)
				continue;

			donors.InsertAt(e, 0);
			g.m_aEntries.RemoveOrdered(i);
		}

		foreach (RK29_ResolvedEntry donor : donors)
			g.m_aEntries.Insert(donor);
	}

	//------------------------------------------------------------------------------------------------
	//! The authored id, else one derived from the payload in the order below. An item entry stating
	//! both a prefab and an alias is addressed by the alias while the prefab supplies what is issued.
	static string EntryIdOf(notnull RK29_ChoiceEntryBase def)
	{
		if (RK29_EntryNone.Cast(def))
			return NONE_ENTRY;
		if (def.m_sId != "")
			return def.m_sId;

		RK29_EntryWeapon w = RK29_EntryWeapon.Cast(def);
		if (w)
			return w.m_sWeapon;
		RK29_EntryAttachment a = RK29_EntryAttachment.Cast(def);
		if (a)
			return a.m_sAttachment;
		RK29_EntryGarment gar = RK29_EntryGarment.Cast(def);
		if (gar)
			return gar.m_sGarment;
		RK29_EntryItem it = RK29_EntryItem.Cast(def);
		if (it)
		{
			if (it.m_sAlias != "")
				return it.m_sAlias;
			if (it.m_sPrefab != ResourceName.Empty)
				return FilePath.StripPath(it.m_sPrefab);
		}
		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! Garments, grenades and magazines are all RK29_EntryItem, so the list they come from is asked.
	static bool ListFits(notnull RK29_ResolvedGroup g, notnull RK29_ChoiceGroup from)
	{
		if (g.IsWeaponGroup() || g.IsClothingGroup())
			return false;
		if (g.IsGearSetGroup())
			return RK29_GearSetGroup.Cast(from) != null;
		if (g.IsFacePaintGroup())
			return RK29_FacePaintGroup.Cast(from) != null;

		RK29_GarmentAttachmentGroup on = RK29_GarmentAttachmentGroup.Cast(from);
		if (g.IsGarmentAttachmentGroup())
			return on && on.m_sGarmentSlot == g.m_sGarmentSlot && on.m_sSlot == g.m_sSlotOnGarment;

		return RK29_ItemGroup.Cast(from) && !on;
	}

	//------------------------------------------------------------------------------------------------
	static string GunTypeId(RK29_EGunType type)
	{
		if (type == RK29_EGunType.NONE)
			return "";

		string id = typename.EnumToString(RK29_EGunType, type);
		id.ToLower();
		return id;
	}

	//------------------------------------------------------------------------------------------------
	//! The count an entry cannot be stepped below - a negative authored minimum means none.
	static int FloorOf(notnull RK29_ResolvedEntry entry)
	{
		if (entry.m_iMin < 0)
			return 0;
		return entry.m_iMin;
	}

	//------------------------------------------------------------------------------------------------
	//! Three rules in order: an authored m_iMax wins; an entry authoring none gets one implied from
	//! what it carries; the hard ceiling caps both. the one funnel every count passes through - the
	//! menu's steppers and the server's resolve both read it, so the two cannot disagree.
	static int CeilingOf(notnull RK29_ResolvedEntry entry)
	{
		int ceiling = entry.m_iMax;
		if (ceiling < 0)
		{
			int carried = entry.m_iDefault;
			if (entry.m_iMin > carried)
				carried = entry.m_iMin;

			ceiling = carried * COUNT_IMPLIED_FACTOR;
			if (ceiling < COUNT_IMPLIED_FLOOR)
				ceiling = COUNT_IMPLIED_FLOOR;
		}

		if (ceiling > COUNT_HARD_CEILING)
			ceiling = COUNT_HARD_CEILING;

		return ceiling;
	}

	//------------------------------------------------------------------------------------------------
	//! One item entry's prefab: a garment's own, else the literal one, else the faction's for its
	//! alias. Takes a faction key rather than a composed kit, so the menu can ask before anything is
	//! composed. Silent about what it cannot resolve, where the emit path logs a config error.
	static ResourceName ResolveItemPrefabFor(RK29_EntryItem item, string factionKey,
		notnull RK29_KitSetup setup)
	{
		if (!item)
			return ResourceName.Empty;

		RK29_EntryGarment garment = RK29_EntryGarment.Cast(item);
		if (garment)
			return GarmentPrefabOf(setup, garment);

		if (item.m_sPrefab != ResourceName.Empty)
			return item.m_sPrefab;

		if (item.m_sAlias == "")
			return ResourceName.Empty;
		return setup.ResolveAlias(item.m_sAlias, factionKey);
	}

	//------------------------------------------------------------------------------------------------
	//! Would this spend overrun the group's budget? False for anything that is not BUDGETED.
	static bool OverBudget(notnull RK29_ResolvedGroup g, int spend)
	{
		return g.m_eKind == RK29_EChoiceKind.BUDGETED && g.m_iBudget > 0 && spend > g.m_iBudget;
	}

	//------------------------------------------------------------------------------------------------
	//! Does this spend fall short of the group's floor? False for anything that is not BUDGETED and
	//! for a group that authored none.
	//!
	//! Not a clamp anywhere, and deliberately so: unlike overspending, a short group is left as the
	//! player set it - the counts stand, the preview wears them, and only Apply refuses (see
	//! RK29_LoadoutMenu.RefuseApply). Resetting it to defaults on the way through would fight the
	//! player mid-trade, since emptying one row to fill another passes through short.
	static bool UnderMin(notnull RK29_ResolvedGroup g, int spend)
	{
		return g.m_eKind == RK29_EChoiceKind.BUDGETED && g.m_iBudgetMin > 0
			&& spend < g.m_iBudgetMin;
	}

	//------------------------------------------------------------------------------------------------
	//! A floor above the ceiling is a group nothing could ever satisfy, so the ceiling wins. Said
	//! here once for both the authored pair and whatever an override leaves behind; the lint
	//! complains about the authoring separately, this only keeps the runtime answerable.
	static void ClampBudgetMin(notnull RK29_ResolvedGroup g)
	{
		if (g.m_iBudgetMin > g.m_iBudget)
			g.m_iBudgetMin = g.m_iBudget;
	}

	//------------------------------------------------------------------------------------------------
	//! The first group of this kit's offer whose picks fall short of its floor, by id, or "" when
	//! every pool is satisfied. The server's own reading of what the picker refuses to send: the
	//! offer is rebuilt here from the kit and the wire, so a hand-made request is measured against
	//! the same numbers the menu measured.
	static string FirstUnderMinGroup(RK29_SideKit sideKit, RK29_KitSetup setup,
		array<ref RK29_ChoicePick> picks)
	{
		if (!sideKit || !setup)
			return "";

		array<ref RK29_ResolvedGroup> offer = {};
		RK29_OfferBuilder.BuildOffer(sideKit, setup, picks, offer);
		foreach (RK29_ResolvedGroup g : offer)
		{
			if (g && UnderMin(g, RK29_GroupAnswer.SpendOf(g, picks)))
				return g.m_sId;
		}
		return "";
	}

	//============================================================================================
	// Weapon slots
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	static ResourceName WeaponPrefabOfId(notnull RK29_KitSetup setup, string id)
	{
		RK29_WeaponDef def = setup.FindWeaponDef(id);
		if (!def)
		{
			// ComplainOnce, not Print: the menu runs this per weapon group on every pick
			ComplainOnce(string.Format("[RK29] config ERROR - weapon id '%1' is not in the weapon"
				+ " catalog", id), LogLevel.ERROR);
			return ResourceName.Empty;
		}
		return def.m_sPrefab;
	}
}
