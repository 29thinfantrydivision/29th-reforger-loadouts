//------------------------------------------------------------------------------------------------
//! Checks on garments: gear rules, garment attachments and what a kit starts in.
//------------------------------------------------------------------------------------------------
class RK29_LintClothes
{
	//------------------------------------------------------------------------------------------------
	static void VerifyGearRules(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		array<string> ruleIds = {};
		RK29_FitRuleIndex index = setup.FitRules();
		foreach (RK29_GearRule gearRule : setup.m_aGearRules)
		{
			if (!gearRule)
				continue;
			string where = "gear rule '" + gearRule.m_sId + "'";
			if (ruleIds.Contains(gearRule.m_sId))
				RK29_LintReport.Complain(where + " is written twice", said);
			ruleIds.Insert(gearRule.m_sId);

			if (!RK29_FitRuleIndex.NamesAnything(gearRule.m_aGear))
				RK29_LintReport.Complain(where + " names no garment", said);
			if (!RK29_FitRuleIndex.NamesAnything(gearRule.m_aOnlyWith))
				RK29_LintReport.Complain(where + " names no gun in m_aOnlyWith", said);
			RK29_LintAttachments.ComplainIfFitNamesWrong(setup, index, gearRule.m_aOnlyWith, RK29_LintAttachments.FIT_GUNS, where + " m_aOnlyWith",
				said);
			if (!gearRule.m_aGear)
				continue;
			foreach (string garmentId : gearRule.m_aGear)
			{
				if (!setup.FindGarmentDef(garmentId))
					RK29_LintReport.Complain(string.Format("%1 names '%2', which is no garment", where, garmentId), said);
			}
		}
		if (ruleIds.IsEmpty())
			return;

		array<string> used = {};
		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
		{
			if (!sideKit)
				continue;
			RK29_KitComposition comp = sideKit.Composition();
			if (!comp)
				continue;

			array<ref RK29_ResolvedGroup> groups = {};
			RK29_LintKit.CollectOwnGroups(setup, sideKit, comp, groups);
			foreach (RK29_ResolvedGroup g : groups)
			{
				if (g && g.IsClothingGroup())
					VerifyGearRulesOn(setup, sideKit, g, groups, used, said);
			}
		}

		foreach (string ruleId : ruleIds)
		{
			if (!used.Contains(ruleId))
				RK29_LintReport.Warn(string.Format("gear rule '%1' greys nothing out on any kit", ruleId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifyGearRulesOn(notnull RK29_KitSetup setup, notnull RK29_SideKit sideKit,
		notnull RK29_ResolvedGroup worn, notnull array<ref RK29_ResolvedGroup> groups,
		notnull array<string> used, notnull array<string> said)
	{
		bool limited = false;
		foreach (RK29_ResolvedEntry e : worn.m_aEntries)
		{
			array<RK29_IndexedFitRule> rules = {};
			RK29_GearRuleBlocks.CollectGearRules(setup, e, rules);
			if (rules.IsEmpty())
				continue;

			limited = true;
			RK29_ResolvedGroup source = RK29_GearRuleBlocks.FindGearRuleSource(groups, rules, setup);
			if (!source)
			{
				RK29_LintReport.Complain(string.Format("kit '%1' offers '%2' in list '%3', but none of the guns gear"
					+ " rule '%4' allows it with", sideKit.m_sKitName, e.m_sId, worn.m_sId, rules[0].m_sId), said);
			}
			foreach (RK29_IndexedFitRule indexed : rules)
			{
				if (!used.Contains(indexed.m_sId) && (!source || RefusesAGun(setup, indexed, source)))
					used.Insert(indexed.m_sId);
			}
		}
		if (!limited || worn.m_bAllowEmpty)
			return;

		foreach (RK29_ResolvedGroup guns : groups)
		{
			if (!guns || !guns.IsWeaponGroup())
				continue;
			foreach (RK29_ResolvedEntry gun : guns.m_aEntries)
			{
				if (gun && !CanWearWith(setup, worn, groups, guns, gun))
					RK29_LintReport.Complain(string.Format("kit '%1' must wear something from list '%2', but gear rules"
						+ " leave nothing in it for gun '%3'", sideKit.m_sKitName, worn.m_sId, gun.m_sId), said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool RefusesAGun(notnull RK29_KitSetup setup, notnull RK29_IndexedFitRule indexed,
		notnull RK29_ResolvedGroup guns)
	{
		array<RK29_IndexedFitRule> alone = {indexed};
		foreach (RK29_ResolvedEntry gun : guns.m_aEntries)
		{
			if (gun && !RK29_GearRuleBlocks.GearRulesAllow(alone, gun, setup))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool CanWearWith(notnull RK29_KitSetup setup, notnull RK29_ResolvedGroup worn,
		notnull array<ref RK29_ResolvedGroup> groups, notnull RK29_ResolvedGroup guns,
		notnull RK29_ResolvedEntry gun)
	{
		foreach (RK29_ResolvedEntry e : worn.m_aEntries)
		{
			if (!e || !e.m_Def || e.m_Def.m_bDonorOnly)
				continue;

			array<RK29_IndexedFitRule> rules = {};
			RK29_GearRuleBlocks.CollectGearRules(setup, e, rules);
			if (rules.IsEmpty() || RK29_GearRuleBlocks.GearRulesAllow(rules, gun, setup))
				return true;

			RK29_ResolvedGroup source = RK29_GearRuleBlocks.FindGearRuleSource(groups, rules, setup);
			if (source && source != guns)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static void ComplainIfSideClothesWrong(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull array<string> outTypes, notnull array<string> said)
	{
		if (!sideKit.m_aSideClothes)
			return;

		array<string> own = {};
		foreach (RK29_SideClothes clothes : sideKit.m_aSideClothes)
		{
			if (!clothes)
				continue;
			string place = string.Format("side '%1' clothes type '%2'", sideKit.m_sSideFactionKey,
				clothes.m_sType);
			if (clothes.m_sType == "")
				RK29_LintReport.Complain(place + " has no m_sType, so no slot can ask for it", said);
			else if (own.Contains(clothes.m_sType))
				RK29_LintReport.Complain(place + " is written twice - only the first is read", said);
			own.Insert(clothes.m_sType);
			if (!outTypes.Contains(clothes.m_sType))
				outTypes.Insert(clothes.m_sType);

			ComplainIfNoSuchGarment(setup, clothes.m_aGarments, place, said, true);
			ComplainIfNoSuchGarment(setup, clothes.m_aDonorGarments, place, said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfNoSuchGarment(notnull RK29_KitSetup setup,
		array<string> garments, string place, notnull array<string> said, bool noneAllowed = false)
	{
		if (!garments)
			return;

		foreach (string id : garments)
		{
			if (id == RK29_KitResolve.NONE_ENTRY && noneAllowed)
				continue;
			if (!setup.FindGarmentDef(id))
				RK29_LintReport.Complain(string.Format("%1 names garment '%2', which is not in RK29_Garments.conf", place,
					id), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void ComplainIfClothingSlotWrong(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull RK29_ClothingSlot slot, notnull array<string> types,
		notnull array<string> outTaken, notnull array<string> outHeld, notnull array<string> said)
	{
		string place = string.Format("kit '%1' clothing slot '%2'", sideKit.m_sKitName, slot.m_sSlot);
		if (slot.m_sSlot == "")
			RK29_LintReport.Complain(place + " has no m_sSlot", said);
		else if (!RK29_MenuTileColumn.IsWornSlot(slot.m_sSlot))
			RK29_LintReport.Complain(place + " is no place clothes go, so the menu never shows it", said);

		if (slot.m_aTypes)
		{
			foreach (string type : slot.m_aTypes)
			{
				if (type == RK29_KitResolve.NONE_ENTRY)
					continue;
				if (!types.Contains(type))
					RK29_LintReport.Complain(string.Format("%1 takes clothes type '%2', which no roster has", place, type),
						said);
				if (!outTaken.Contains(type))
					outTaken.Insert(type);
			}
		}
		ComplainIfNoSuchGarment(setup, slot.m_aGarments, place, said, true);
		ComplainIfNoSuchGarment(setup, slot.m_aDonorGarments, place, said);

		RK29_SlotClothes made = RK29_SlotClothes.Make(slot, sideKit);
		RK29_LintNames.ComplainIfGroupReserved(made, place, said);
		array<string> seen = {};
		foreach (RK29_ChoiceEntryBase e : made.m_aEntries)
		{
			RK29_EntryGarment garment = RK29_EntryGarment.Cast(e);
			if (!garment)
				continue;
			if (seen.Contains(garment.m_sGarment))
				RK29_LintReport.Complain(string.Format("%1 has garment '%2' more than once - the first is kept, with its"
					+ " mark", place, garment.m_sGarment), said);
			seen.Insert(garment.m_sGarment);
			outHeld.Insert(garment.m_sGarment);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void TallyWornStarts(notnull RK29_SideKit sideKit, notnull RK29_KitComposition comp,
		notnull RK29_ClothingSlot slot, notnull array<string> hits, notnull array<string> misses)
	{
		if (!slot.m_aDefaultList)
			return;

		RK29_SlotClothes made = RK29_SlotClothes.Make(slot, sideKit);
		foreach (string startId : slot.m_aDefaultList)
		{
			RK29_LintReport.TallyChange(string.Format("role '%1' clothing slot '%2' starts on '%3', which no kit saying"
				+ " so has there", comp.m_sRole, slot.m_sSlot, startId),
				RK29_SlotFill.Holds(made, startId), hits, misses);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A garment-attachment group names two slots, and an empty one fails silently: no garment slot
	//! routes its rows to the equipment map, where a helmet attachment never equips; no slot on the
	//! garment makes them carried items, where night vision does nothing. And a kit offering one must
	//! dress the garment slot it rides on, or EnforceGarmentSlots greys the whole group with nothing
	//! to name.
	static void VerifyGarmentAttachments(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			if (homes[i] == RK29_LintContext.HOME_CATALOG)
				ComplainIfHalfAddressed(g, "catalog", said);
			else if (homes[i] == RK29_LintContext.HOME_INLINE)
				ComplainIfHalfAddressed(g, inlineWhere[i], said);
		}

		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
			ComplainIfHostUndressed(setup, sideKit, said);

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 garment-attachment group(s) cannot be worn"
				+ " as written", said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	static void VerifyGarmentRows(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			if (!g || !g.m_aEntries)
				continue;

			bool worn = RK29_GarmentAttachmentGroup.Cast(g) != null;
			string where = "catalog";
			if (homes[i] == RK29_LintContext.HOME_INLINE)
				where = inlineWhere[i];

			foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
			{
				RK29_EntryItem item = RK29_EntryItem.Cast(e);
				if (!item)
					continue;

				string place = string.Format("%1 group '%2' row '%3'", where, g.m_sId,
					RK29_KitResolve.EntryIdOf(item));
				RK29_EntryGarment garment = RK29_EntryGarment.Cast(item);
				if (!garment)
				{
					if (worn && (item.m_sAlias == "" || item.m_sPrefab != ResourceName.Empty))
						RK29_LintReport.Complain(place + " names neither a garment nor only a per-faction alias -"
							+ " a garment worn by every side is written once in RK29_Garments.conf"
							+ " and the row names it", said);
					continue;
				}

				if (!worn)
					RK29_LintReport.Complain(place + " names a garment in a list nobody wears - garment rows belong"
						+ " in garment-attachment lists, what is worn in the roster's m_aClothes", said);
				else if (!setup.FindGarmentDef(garment.m_sGarment))
					RK29_LintReport.Complain(string.Format("%1 names the garment '%2', which RK29_Garments.conf does"
						+ " not have", place, garment.m_sGarment), said);

				if (item.m_sPrefab != ResourceName.Empty || item.m_sAlias != ""
					|| item.m_sType != "")
					RK29_LintReport.Complain(place + " states a prefab, alias or type beside its garment -"
						+ " the garment states what is worn", said);
			}
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 garment row problem(s)", said.Count()),
				LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfHalfAddressed(RK29_ChoiceGroup g, string where,
		notnull array<string> said)
	{
		RK29_GarmentAttachmentGroup on = RK29_GarmentAttachmentGroup.Cast(g);
		if (!on || (on.m_sGarmentSlot != "" && on.m_sSlot != ""))
			return;

		RK29_LintReport.Complain(string.Format("%1 garment-attachment group '%2' lacks a garment"
			+ " slot or a slot on it - nothing in it can be worn", where, on.m_sId), said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfHostUndressed(notnull RK29_KitSetup setup, RK29_SideKit sideKit,
		notnull array<string> said)
	{
		if (!sideKit)
			return;
		RK29_KitComposition comp = sideKit.Composition();
		if (!comp)
			return;

		array<RK29_OverrideSubstitute> subs = {};
		RK29_KitOverrides.CollectSubstitutions(sideKit, comp, setup, subs);
		array<RK29_ChoiceGroup> groups = {};
		RK29_LintKit.CollectKitGroups(setup, comp, subs, groups);

		foreach (RK29_ChoiceGroup g : groups)
		{
			RK29_GarmentAttachmentGroup on = RK29_GarmentAttachmentGroup.Cast(g);
			if (!on || on.m_sGarmentSlot == "")
				continue;

			bool dressed = false;
			foreach (RK29_ChoiceGroup other : groups)
			{
				RK29_SlotClothes worn = RK29_SlotClothes.Cast(other);
				if (worn && worn.m_sId == on.m_sGarmentSlot)
				{
					dressed = true;
					break;
				}
			}
			if (dressed)
				continue;

			RK29_LintReport.Complain(string.Format("kit '%1' offers garment-attachment group '%2'"
				+ " on slot %3 but dresses nothing there - every row in it will be greyed",
				sideKit.m_sKitName, on.m_sId, on.m_sGarmentSlot), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void VerifyWornStarts(notnull RK29_SideKit sideKit, notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		foreach (RK29_SideKit played : sideKit.AsPlayed())
		{
			array<ref RK29_ResolvedGroup> offer = {};
			RK29_OfferBuilder.BuildOffer(played, setup, null, offer);
			ComplainIfWornStartBlocked(sideKit.m_sKitName, offer, said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfWornStartBlocked(string kitName,
		notnull array<ref RK29_ResolvedGroup> offer, notnull array<string> said)
	{
		foreach (RK29_ResolvedGroup g : offer)
		{
			if (!g || !g.IsClothingGroup())
				continue;

			string start = "";
			RK29_ResolvedEntry e = null;
			foreach (string id : g.m_aDefaultList)
			{
				if (id == RK29_KitResolve.NONE_ENTRY)
				{
					if (g.NoneAllowed())
						break;
					continue;
				}
				e = g.FindEntry(id);
				if (e)
				{
					start = id;
					break;
				}
			}
			if (!e || !e.m_bBlocked || e.m_bByRule || e.m_sBlockedGroup == "")
				continue;

			string why = "leaves no room for '" + e.m_sBlockedGroup + "', which it must wear";
			if (e.m_sBlockedEntry != "")
				why = "cannot be worn with '" + e.m_sBlockedEntry + "' in '" + e.m_sBlockedGroup + "'";
			RK29_LintReport.Complain("kit '" + kitName + "' starts on '" + start + "' in '" + g.m_sId + "', which "
				+ why, said);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void ComplainIfWornListEmpty(notnull RK29_SideKit sideKit,
		notnull array<ref RK29_ResolvedGroup> groups, notnull array<string> said)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || g.m_sWornSlot == "" || g.m_bAllowEmpty || g.m_bShed)
				continue;
			if (!RK29_LintKit.AnyoneCanWear(g))
				RK29_LintReport.Complain(string.Format("kit '%1' must wear something from list '%2', but it"
					+ " is empty or donor only for this side", sideKit.m_sKitName, g.m_sId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void ComplainIfWornListTaggedAway(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull RK29_KitComposition comp,
		notnull array<RK29_Override> overrides, notnull array<RK29_OverrideSubstitute> subs,
		notnull array<ref RK29_ResolvedGroup> groups, notnull array<string> said)
	{
		RK29_TagsOff off = new RK29_TagsOff();
		RK29_KitTags.CollectOff(setup, sideKit.m_sSideFactionKey, RK29_KitTags.RoleOf(sideKit), off);
		if (off.IsEmpty())
			return;

		array<ref RK29_ResolvedGroup> tagged = {};
		RK29_OfferBuilder.CollectKitOwnGroups(sideKit, comp, overrides, subs, setup, off, tagged);
		RK29_OverrideVerbs.ApplyContents(overrides, setup, off, sideKit.m_sSideFactionKey, tagged);
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || g.m_sWornSlot == "" || g.m_bAllowEmpty || !RK29_LintKit.AnyoneCanWear(g))
				continue;
			RK29_ResolvedGroup after = RK29_OfferPath.FindGroupOwnedBy(tagged, "", g.m_sId);
			if (!after || !RK29_LintKit.AnyoneCanWear(after))
				RK29_LintReport.Complain(string.Format("kit '%1' must wear something from list '%2', but"
					+ " everything it holds for this side is behind a tag that is off at start",
					sideKit.m_sKitName, g.m_sId), said);
		}
	}
}
