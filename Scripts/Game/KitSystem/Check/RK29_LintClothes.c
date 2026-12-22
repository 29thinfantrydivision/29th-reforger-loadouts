//------------------------------------------------------------------------------------------------
//! Checks on garments: gear rules, garment attachments and what a kit starts in.
//------------------------------------------------------------------------------------------------
class RK29_LintClothes
{
	//------------------------------------------------------------------------------------------------
	static void VerifyGearRules(notnull RK29_LintRun run)
	{
		RK29_KitSetup setup = run.m_Setup;
		array<string> ruleIds = {};
		RK29_FitRuleIndex index = setup.FitRules();
		foreach (RK29_GearRule gearRule : setup.m_GearRules.m_aAll)
		{
			if (!gearRule)
				continue;
			string where = "gear rule '" + gearRule.m_sId + "'";
			RK29_LintReport.ComplainIfTwice(gearRule.m_sId, where, ruleIds);

			if (!RK29_FitRuleIndex.NamesAnything(gearRule.m_aGear))
				RK29_LintReport.Complain(where + " names no garment");
			if (!RK29_FitRuleIndex.NamesAnything(gearRule.m_aOnlyWith))
				RK29_LintReport.Complain(where + " names no gun in m_aOnlyWith");
			RK29_LintAttachments.ComplainIfFitNamesWrong(setup, index, gearRule.m_aOnlyWith, RK29_LintAttachments.FIT_GUNS, where + " m_aOnlyWith");
			if (!gearRule.m_aGear)
				continue;
			foreach (string garmentId : gearRule.m_aGear)
			{
				if (!setup.m_Garments.Find(garmentId))
					RK29_LintReport.Complain(string.Format("%1 names '%2', which is no garment", where, garmentId));
			}
		}
		if (ruleIds.IsEmpty())
			return;

		array<string> used = {};
		foreach (RK29_LintKit kit : run.m_aKits)
		{
			RK29_SideKit sideKit = kit.m_SideKit;

			foreach (RK29_ResolvedGroup g : kit.m_aOwn)
			{
				if (g && g.IsClothingGroup())
					VerifyGearRulesOn(setup, sideKit, g, kit.m_aOwn, used);
			}
		}

		foreach (string ruleId : ruleIds)
		{
			if (!used.Contains(ruleId))
				RK29_LintReport.Warn(string.Format("gear rule '%1' greys nothing out on any kit", ruleId));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifyGearRulesOn(notnull RK29_KitSetup setup, notnull RK29_SideKit sideKit,
		notnull RK29_ResolvedGroup worn, notnull array<ref RK29_ResolvedGroup> groups,
		notnull array<string> used)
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
					+ " rule '%4' allows it with", sideKit.m_sKitName, e.m_sId, worn.m_sId, rules[0].m_sId));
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
						+ " leave nothing in it for gun '%3'", sideKit.m_sKitName, worn.m_sId, gun.m_sId));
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
		notnull RK29_SideSetup side, notnull array<string> outTypes)
	{
		if (!side.m_aClothes)
			return;

		array<string> own = {};
		foreach (RK29_SideClothes clothes : side.m_aClothes)
		{
			if (!clothes)
				continue;
			string place = string.Format("side '%1' clothes type '%2'", side.m_sFactionKey,
				clothes.m_sType);
			if (clothes.m_sType == "")
				RK29_LintReport.Complain(place + " has no m_sType, so no slot can ask for it");
			else if (own.Contains(clothes.m_sType))
				RK29_LintReport.Complain(place + " is written twice - only the first is read");
			own.Insert(clothes.m_sType);
			if (!outTypes.Contains(clothes.m_sType))
				outTypes.Insert(clothes.m_sType);

			ComplainIfNoSuchGarment(setup, clothes.m_aGarments, place, true);
			ComplainIfNoSuchGarment(setup, clothes.m_aDonorGarments, place);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfNoSuchGarment(notnull RK29_KitSetup setup,
		array<string> garments, string place, bool noneAllowed = false)
	{
		if (!garments)
			return;

		foreach (string id : garments)
		{
			if (id == RK29_EntryNone.ID && noneAllowed)
				continue;
			if (!setup.m_Garments.Find(id))
				RK29_LintReport.Complain(string.Format("%1 names garment '%2', which is not in RK29_Garments.conf", place,
					id));
		}
	}

	//------------------------------------------------------------------------------------------------
	static void ComplainIfClothingSlotWrong(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull RK29_ClothingSlot slot, notnull array<string> types,
		notnull array<string> outTaken, notnull array<string> outHeld)
	{
		string place = string.Format("kit '%1' clothing slot '%2'", sideKit.m_sKitName, slot.m_sSlot);
		if (slot.m_sSlot == "")
			RK29_LintReport.Complain(place + " has no m_sSlot");
		else if (!RK29_WornSlots.NAMES.Contains(slot.m_sSlot))
			RK29_LintReport.Complain(place + " is no place clothes go, so the menu never shows it");

		if (slot.m_aTypes)
		{
			foreach (string type : slot.m_aTypes)
			{
				if (type == RK29_EntryNone.ID)
					continue;
				if (!types.Contains(type))
					RK29_LintReport.Complain(string.Format("%1 takes clothes type '%2', which no roster has", place, type));
				if (!outTaken.Contains(type))
					outTaken.Insert(type);
			}
		}
		ComplainIfNoSuchGarment(setup, slot.m_aGarments, place, true);
		ComplainIfNoSuchGarment(setup, slot.m_aDonorGarments, place);

		RK29_SlotClothes made = RK29_SlotClothes.Make(slot, sideKit);
		RK29_LintNames.ComplainIfGroupReserved(made, place);
		array<string> seen = {};
		foreach (RK29_ChoiceEntryBase e : made.m_aEntries)
		{
			RK29_EntryGarment garment = RK29_EntryGarment.Cast(e);
			if (!garment)
				continue;
			if (seen.Contains(garment.m_sGarment))
				RK29_LintReport.Complain(string.Format("%1 has garment '%2' more than once - the first is kept, with its"
					+ " mark", place, garment.m_sGarment));
			seen.Insert(garment.m_sGarment);
			outHeld.Insert(garment.m_sGarment);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void TallyWornStarts(notnull RK29_SideKit sideKit, notnull RK29_KitComposition comp,
		notnull RK29_ClothingSlot slot, notnull RK29_LintTally tally)
	{
		if (!slot.m_aDefaultList)
			return;

		RK29_SlotClothes made = RK29_SlotClothes.Make(slot, sideKit);
		foreach (string startId : slot.m_aDefaultList)
		{
			tally.Note(string.Format("role '%1' clothing slot '%2' starts on '%3', which no kit saying"
				+ " so has there", comp.m_sRole, slot.m_sSlot, startId), RK29_SlotFill.Holds(made, startId));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A garment-attachment group names two slots, and an empty one fails silently: no garment slot
	//! routes its rows to the equipment map, where a helmet attachment never equips; no slot on the
	//! garment makes them carried items, where night vision does nothing. And a kit offering one must
	//! dress the garment slot it rides on, or EnforceGarmentSlots greys the whole group with nothing
	//! to name.
	static void VerifyGarmentAttachments(notnull RK29_LintRun run)
	{
		foreach (RK29_LintList list : run.m_aLists)
			ComplainIfHalfAddressed(list.m_Group, list.m_sWhere);

		foreach (RK29_LintKit kit : run.m_aKits)
			ComplainIfHostUndressed(kit);
	}

	//------------------------------------------------------------------------------------------------
	static void VerifyGarmentRows(notnull RK29_LintRun run)
	{
		foreach (RK29_LintList list : run.m_aLists)
		{
			RK29_ChoiceGroup g = list.m_Group;
			if (!g.m_aEntries)
				continue;

			bool worn = RK29_GarmentAttachmentGroup.Cast(g) != null;

			foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
			{
				RK29_EntryItem item = RK29_EntryItem.Cast(e);
				if (!item)
					continue;

				string place = string.Format("%1 group '%2' row '%3'", list.m_sWhere, g.m_sId,
					item.Id());
				RK29_EntryGarment garment = RK29_EntryGarment.Cast(item);
				if (!garment)
				{
					if (worn && (item.m_sAlias == "" || item.m_sPrefab != ResourceName.Empty))
						RK29_LintReport.Complain(place + " names neither a garment nor only a per-faction alias -"
							+ " a garment worn by every side is written once in RK29_Garments.conf"
							+ " and the row names it");
					continue;
				}

				if (!worn)
					RK29_LintReport.Complain(place + " names a garment in a list nobody wears - garment rows belong"
						+ " in garment-attachment lists, what is worn in the roster's m_aClothes");
				else if (!run.m_Setup.m_Garments.Find(garment.m_sGarment))
					RK29_LintReport.Complain(string.Format("%1 names the garment '%2', which RK29_Garments.conf does"
						+ " not have", place, garment.m_sGarment));

				if (item.m_sPrefab != ResourceName.Empty || item.m_sAlias != ""
					|| item.m_sType != "")
					RK29_LintReport.Complain(place + " states a prefab, alias or type beside its garment -"
						+ " the garment states what is worn");
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfHalfAddressed(RK29_ChoiceGroup g, string where)
	{
		RK29_GarmentAttachmentGroup on = RK29_GarmentAttachmentGroup.Cast(g);
		if (!on || (on.m_sGarmentSlot != "" && on.m_sSlot != ""))
			return;

		RK29_LintReport.Complain(string.Format("%1 garment-attachment group '%2' lacks a garment"
			+ " slot or a slot on it - nothing in it can be worn", where, on.m_sId));
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfHostUndressed(notnull RK29_LintKit kit)
	{
		array<RK29_ChoiceGroup> groups = {};
		RK29_LintKit.CollectKitGroups(kit.m_Ctx, groups);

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
				kit.m_SideKit.m_sKitName, on.m_sId, on.m_sGarmentSlot));
		}
	}

	//------------------------------------------------------------------------------------------------
	static void VerifyWornStarts(notnull RK29_SideKit sideKit, notnull RK29_KitSetup setup)
	{
		foreach (RK29_SideKit played : sideKit.AsPlayed())
		{
			array<ref RK29_ResolvedGroup> offer = RK29_OfferBuilder.Build(played, setup, null).m_aGroups;
			ComplainIfWornStartBlocked(sideKit.m_sKitName, offer);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfWornStartBlocked(string kitName,
		notnull array<ref RK29_ResolvedGroup> offer)
	{
		foreach (RK29_ResolvedGroup g : offer)
		{
			if (!g || !g.IsClothingGroup())
				continue;

			string start = "";
			RK29_ResolvedEntry e = null;
			foreach (string id : g.m_aDefaultList)
			{
				if (id == RK29_EntryNone.ID)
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
				+ why);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void ComplainIfWornListEmpty(notnull RK29_SideKit sideKit,
		notnull array<ref RK29_ResolvedGroup> groups)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || g.m_sWornSlot == "" || g.m_bAllowEmpty || g.m_bShed)
				continue;
			if (!RK29_LintKit.AnyoneCanWear(g))
				RK29_LintReport.Complain(string.Format("kit '%1' must wear something from list '%2', but it"
					+ " is empty or donor only for this side", sideKit.m_sKitName, g.m_sId));
		}
	}

	//------------------------------------------------------------------------------------------------
	static void ComplainIfWornListTaggedAway(notnull RK29_OfferContext ctx,
		notnull array<ref RK29_ResolvedGroup> groups)
	{
		RK29_OfferContext atStart = RK29_OfferContext.Of(ctx.m_SideKit, ctx.m_Setup);
		if (atStart.m_TagsOff.IsEmpty())
			return;

		array<ref RK29_ResolvedGroup> tagged = {};
		RK29_OfferBuilder.CollectOwnGroups(atStart, tagged);
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || g.m_sWornSlot == "" || g.m_bAllowEmpty || !RK29_LintKit.AnyoneCanWear(g))
				continue;
			RK29_ResolvedGroup after = RK29_OfferPath.FindGroupOwnedBy(tagged, "", g.m_sId);
			if (!after || !RK29_LintKit.AnyoneCanWear(after))
				RK29_LintReport.Complain(string.Format("kit '%1' must wear something from list '%2', but"
					+ " everything it holds for this side is behind a tag that is off at start",
					ctx.m_SideKit.m_sKitName, g.m_sId));
		}
	}
}
