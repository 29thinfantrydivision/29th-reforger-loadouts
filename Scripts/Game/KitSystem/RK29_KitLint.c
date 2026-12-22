//------------------------------------------------------------------------------------------------
//! Boot-time config sweep: everything that reads RK29_KitSetup.conf and its catalogs, looking for
//! authoring mistakes the runtime would answer silently. Reads only, logs only, once from
//! LoadSetup.
//------------------------------------------------------------------------------------------------
class RK29_KitLint
{
	//------------------------------------------------------------------------------------------------
	//! Compositions and prefab reads come through the caches RK29_KitCompose and RK29_KitResolve
	//! keep, so this costs loads the first offer build would pay anyway.
	static void Run(notnull RK29_KitSetup setup)
	{
		array<RK29_ChoiceGroup> lists = {};
		array<string> homes = {};
		array<string> inlineWhere = {};
		CollectAllLists(setup, lists, homes, inlineWhere);

		ReportUnloadedContent(setup, lists, homes, inlineWhere);
		VerifyItemTypes(setup, lists, homes, inlineWhere);
		map<string, ref array<RK29_WeaponDef>> attachmentReach = new map<string, ref array<RK29_WeaponDef>>();
		map<string, string> standsIn = new map<string, string>();
		map<string, ref array<string>> gunKinds = new map<string, ref array<string>>();
		CollectAttachmentReach(setup, attachmentReach, standsIn, gunKinds);
		VerifyAttachmentSeats(setup, attachmentReach, standsIn, gunKinds);
		VerifySideGear(setup);
		VerifyWeaponSlots(setup, attachmentReach);
		VerifySubstitutions(setup);
		VerifySideSubstitutions(setup);
		VerifySideOptOuts(setup);
		VerifyOverrideTargets(setup);
		VerifyKitLines(setup);
		VerifyDefaultKits(setup);
		VerifyTargetsReached(setup);
		VerifyContents(setup);
		VerifyDuplicateEntries(setup, lists, homes, inlineWhere);
		VerifyNoneEntries(setup, lists, homes, inlineWhere);
		VerifyStarts(setup, lists, homes, inlineWhere);
		VerifySorting(setup, lists, homes, inlineWhere);
		VerifyBudgets(setup, lists, homes, inlineWhere);
		VerifyFactionKeys(setup, lists, homes, inlineWhere);
		VerifyAmmo(setup);
		VerifyVersions(setup);
		VerifyExclusions(setup);
		VerifyGarmentAttachments(setup, lists, homes, inlineWhere);
		VerifyGarmentRows(setup, lists, homes, inlineWhere);
		VerifyWireIds(setup, lists, homes, inlineWhere);
		VerifyGearSets(setup, lists, homes, inlineWhere);
		VerifyTags(setup, lists, homes, inlineWhere);
		VerifyFitRules(setup, attachmentReach);
		VerifyGearRules(setup);
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifyFitRules(notnull RK29_KitSetup setup,
		notnull map<string, ref array<RK29_WeaponDef>> reach)
	{
		array<string> said = {};
		RK29_FitRuleIndex index = setup.FitRules();

		array<string> listIds = {};
		foreach (RK29_GearList list : setup.m_aGearLists)
		{
			if (!list)
				continue;
			string place = "fit rule list '" + list.m_sId + "'";
			if (listIds.Contains(list.m_sId))
				Complain(place + " is written twice", said);
			listIds.Insert(list.m_sId);
			if (setup.FindWeaponDef(list.m_sId) || setup.FindAttachmentDef(list.m_sId))
				Complain(place + " has the name of a gun or an attachment", said);
			if (index.ListReachesItself(list.m_sId))
				Complain(place + " contains itself", said);
			if (!RK29_FitRuleIndex.NamesAnything(list.m_aMembers))
				Complain(place + " is empty", said);
			ComplainIfFitNamesWrong(setup, index, list.m_aMembers, FIT_ONE_KIND, place, said);
		}

		array<string> ruleIds = {};
		foreach (RK29_AttachmentRule attachmentRule : setup.m_aAttachmentRules)
		{
			if (!attachmentRule)
				continue;
			string where = "attachment rule '" + attachmentRule.m_sId + "'";
			if (ruleIds.Contains(attachmentRule.m_sId))
				Complain(where + " is written twice", said);
			ruleIds.Insert(attachmentRule.m_sId);

			if (!RK29_FitRuleIndex.NamesAnything(attachmentRule.m_aGear))
				Complain(where + " names no gear", said);
			if (!RK29_FitRuleIndex.NamesAnything(attachmentRule.m_aOnlyOn)
				&& !RK29_FitRuleIndex.NamesAnything(attachmentRule.m_aNotOn))
				Complain(where + " names no gun in m_aOnlyOn or m_aNotOn", said);

			ComplainIfFitNamesWrong(setup, index, attachmentRule.m_aGear, FIT_ATTACHMENTS, where + " m_aGear", said);
			ComplainIfFitNamesWrong(setup, index, attachmentRule.m_aOnlyOn, FIT_GUNS, where + " m_aOnlyOn", said);
			ComplainIfFitNamesWrong(setup, index, attachmentRule.m_aNotOn, FIT_GUNS, where + " m_aNotOn", said);
		}

		array<string> limited = {};
		index.CollectLimitedGear(limited);
		foreach (string attachmentId : limited)
		{
			RK29_AttachmentDef def = setup.FindAttachmentDef(attachmentId);
			if (def && !FitsSomeGun(setup, index, def))
				Complain(string.Format("attachment rules leave '%1' on no gun", attachmentId), said);
		}

		WarnIfFitRulesIdle(setup, index, reach, ruleIds, said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifyGearRules(notnull RK29_KitSetup setup)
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
				Complain(where + " is written twice", said);
			ruleIds.Insert(gearRule.m_sId);

			if (!RK29_FitRuleIndex.NamesAnything(gearRule.m_aGear))
				Complain(where + " names no garment", said);
			if (!RK29_FitRuleIndex.NamesAnything(gearRule.m_aOnlyWith))
				Complain(where + " names no gun in m_aOnlyWith", said);
			ComplainIfFitNamesWrong(setup, index, gearRule.m_aOnlyWith, FIT_GUNS, where + " m_aOnlyWith",
				said);
			if (!gearRule.m_aGear)
				continue;
			foreach (string garmentId : gearRule.m_aGear)
			{
				if (!setup.FindGarmentDef(garmentId))
					Complain(string.Format("%1 names '%2', which is no garment", where, garmentId), said);
			}
		}
		if (ruleIds.IsEmpty())
			return;

		array<string> used = {};
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
			if (!comp)
				continue;

			array<ref RK29_ResolvedGroup> groups = {};
			CollectOwnGroups(setup, cls, comp, groups);
			foreach (RK29_ResolvedGroup g : groups)
			{
				if (g && g.IsClothingGroup())
					VerifyGearRulesOn(setup, cls, g, groups, used, said);
			}
		}

		foreach (string ruleId : ruleIds)
		{
			if (!used.Contains(ruleId))
				Warn(string.Format("gear rule '%1' greys nothing out on any kit", ruleId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifyGearRulesOn(notnull RK29_KitSetup setup, notnull RK29_ClassSetup cls,
		notnull RK29_ResolvedGroup worn, notnull array<ref RK29_ResolvedGroup> groups,
		notnull array<string> used, notnull array<string> said)
	{
		bool limited = false;
		foreach (RK29_ResolvedEntry e : worn.m_aEntries)
		{
			array<RK29_IndexedFitRule> rules = {};
			RK29_KitResolve.CollectGearRules(setup, e, rules);
			if (rules.IsEmpty())
				continue;

			limited = true;
			RK29_ResolvedGroup source = RK29_KitResolve.FindGearRuleSource(groups, rules, setup);
			if (!source)
			{
				Complain(string.Format("kit '%1' offers '%2' in list '%3', but none of the guns gear"
					+ " rule '%4' allows it with", cls.m_sKitName, e.m_sId, worn.m_sId, rules[0].m_sId), said);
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
					Complain(string.Format("kit '%1' must wear something from list '%2', but gear rules"
						+ " leave nothing in it for gun '%3'", cls.m_sKitName, worn.m_sId, gun.m_sId), said);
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
			if (gun && !RK29_KitResolve.GearRulesAllow(alone, gun, setup))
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
			RK29_KitResolve.CollectGearRules(setup, e, rules);
			if (rules.IsEmpty() || RK29_KitResolve.GearRulesAllow(rules, gun, setup))
				return true;

			RK29_ResolvedGroup source = RK29_KitResolve.FindGearRuleSource(groups, rules, setup);
			if (source && source != guns)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfFitNamesWrong(notnull RK29_KitSetup setup,
		notnull RK29_FitRuleIndex index, array<string> names, int wanted, string place,
		notnull array<string> said)
	{
		if (!names)
			return;

		if (names.Contains(""))
			Complain(place + " has an empty name", said);

		bool guns = false;
		bool attachments = false;
		array<string> ids = {};
		index.Expand(names, ids);
		foreach (string id : ids)
		{
			bool gun = setup.FindWeaponDef(id) != null;
			bool attachment = setup.FindAttachmentDef(id) != null;
			if (gun)
				guns = true;
			else if (attachment)
				attachments = true;

			if (!gun && !attachment)
			{
				if (names.Contains(id))
					Complain(string.Format("%1 names '%2', which is no gun, attachment or list", place, id), said);
			}
			else if (wanted == FIT_GUNS && !gun)
			{
				Complain(string.Format("%1 names attachment '%2' where it wants guns", place, id), said);
			}
			else if (wanted == FIT_ATTACHMENTS && !attachment)
			{
				Complain(string.Format("%1 names gun '%2' where it wants attachments", place, id), said);
			}
		}
		if (wanted == FIT_ONE_KIND && guns && attachments)
			Complain(place + " mixes guns and attachments", said);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool FitsSomeGun(notnull RK29_KitSetup setup, notnull RK29_FitRuleIndex index,
		notnull RK29_AttachmentDef def)
	{
		foreach (RK29_WeaponDef gun : setup.m_aWeaponDefs)
		{
			if (gun && index.RefusingRule(def, gun.m_sId, gun.m_sVersionOf) == "")
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnIfFitRulesIdle(notnull RK29_KitSetup setup, notnull RK29_FitRuleIndex index,
		notnull map<string, ref array<RK29_WeaponDef>> reach, notnull array<string> ruleIds,
		notnull array<string> said)
	{
		array<string> used = {};
		foreach (string groupId, array<RK29_WeaponDef> guns : reach)
		{
			RK29_ChoiceGroup g = setup.FindChoiceGroup(groupId);
			if (!g)
				continue;
			array<string> ids = {};
			CollectAttachmentIds(setup, g, ids);
			foreach (RK29_WeaponDef gun : guns)
			{
				array<ResourceName> prefabs = {};
				GunPrefabsOf(gun, prefabs);
				foreach (string id : ids)
				{
					RK29_AttachmentDef def = setup.FindAttachmentDef(id);
					if (def && SeatsOnAny(prefabs, def))
						index.CollectRefusingRules(def, gun.m_sId, gun.m_sVersionOf, used);
				}
			}
		}

		foreach (RK29_WeaponDef gun : setup.m_aWeaponDefs)
		{
			if (!gun)
				continue;
			array<ResourceName> prefabs = {};
			GunPrefabsOf(gun, prefabs);
			foreach (ResourceName prefab : prefabs)
			{
				array<ResourceName> parts = RK29_KitCompose.FilledPartsOf(prefab);
				if (!parts)
					continue;
				foreach (ResourceName part : parts)
				{
					RK29_AttachmentDef def = setup.FindAttachmentByPrefab(part);
					if (def)
						index.CollectRefusingRules(def, gun.m_sId, gun.m_sVersionOf, used);
				}
			}
		}

		foreach (string ruleId : ruleIds)
		{
			if (!used.Contains(ruleId))
				Warn(string.Format("attachment rule '%1' takes nothing off any gun", ruleId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool SeatsOnAny(notnull array<ResourceName> prefabs, notnull RK29_AttachmentDef def)
	{
		if (def.m_sPrefab == ResourceName.Empty)
			return false;

		foreach (ResourceName prefab : prefabs)
		{
			if (!RK29_KitCompose.WeaponRejectsAttachment(prefab, def.m_sPrefab))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectAttachmentReach(notnull RK29_KitSetup setup,
		notnull map<string, ref array<RK29_WeaponDef>> outReach,
		notnull map<string, string> outStandsIn, notnull map<string, ref array<string>> outKinds)
	{
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
			if (!comp || !comp.m_aSlotGuns)
				continue;
			array<RK29_OverrideSubstitute> subs = {};
			RK29_KitResolve.CollectSubstitutions(cls, comp, setup, subs);

			foreach (RK29_SlotGuns slot : comp.m_aSlotGuns)
			{
				array<RK29_WeaponDef> guns = {};
				CollectSlotDefs(setup, subs, slot, guns);
				foreach (RK29_WeaponDef wdef : guns)
				{
					array<string> named = {};
					CollectNamed(slot.m_aAttachments, named);
					AddKinds(wdef.m_sId, named, outKinds);
					foreach (string gid : named)
					{
						string useId = SubstitutedOnGun(subs, wdef, gid);
						if (useId == "")
							continue;
						AddAttachmentReach(setup, useId, wdef, outReach);
						if (useId != gid && !named.Contains(useId))
							outStandsIn.Set(wdef.m_sId + ":" + useId, gid);
					}
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectSlotDefs(notnull RK29_KitSetup setup,
		notnull array<RK29_OverrideSubstitute> subs, notnull RK29_SlotGuns slot,
		notnull array<RK29_WeaponDef> outGuns)
	{
		string slotId;
		if (!RK29_KitResolve.SubstitutedGroupId(subs, "", slot.m_sId, slotId))
			return;

		array<string> gunIds = {};
		CollectWeaponIds(slot, gunIds);
		foreach (string gunId : gunIds)
		{
			RK29_WeaponDef wdef = setup.FindWeaponDef(gunId);
			if (wdef && !outGuns.Contains(wdef))
				outGuns.Insert(wdef);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static string SubstitutedOnGun(notnull array<RK29_OverrideSubstitute> subs,
		notnull RK29_WeaponDef wdef, string groupId)
	{
		string useId;
		if (!RK29_KitResolve.SubstitutedGroupId(subs, wdef.m_sId, groupId, useId, wdef.m_sVersionOf,
			RK29_KitResolve.GunTypeId(wdef.m_eType)))
			return "";
		return useId;
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectNamed(array<string> ids, notnull array<string> outNamed)
	{
		if (!ids)
			return;

		foreach (string id : ids)
		{
			if (id != "" && !outNamed.Contains(id))
				outNamed.Insert(id);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddKinds(string key, array<string> ids,
		notnull map<string, ref array<string>> outKinds)
	{
		if (!ids)
			return;

		array<string> kinds = outKinds.Get(key);
		if (!kinds)
		{
			kinds = {};
			outKinds.Set(key, kinds);
		}
		foreach (string id : ids)
		{
			if (id != "" && !kinds.Contains(id))
				kinds.Insert(id);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifySideGear(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		array<string> warned = {};
		array<string> sides = {};
		array<string> gunTypes = {};
		array<string> gunsTaken = {};
		array<string> clothesTypes = {};
		array<string> clothesTaken = {};
		array<string> hits = {};
		array<string> misses = {};
		map<string, ref array<string>> heldBySide = new map<string, ref array<string>>();
		map<ResourceName, string> sideOfFile = new map<ResourceName, string>();

		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls || sides.Contains(cls.m_sSideFactionKey))
				continue;
			sides.Insert(cls.m_sSideFactionKey);
			array<string> none = {};
			heldBySide.Set(cls.m_sSideFactionKey, none);
			ComplainIfSideGunsWrong(setup, cls, gunTypes, said);
			ComplainIfSideClothesWrong(setup, cls, clothesTypes, said);
			ComplainIfSideOpticsWrong(setup, cls, said);
		}

		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
			if (!comp)
				continue;

			string otherSide;
			if (sideOfFile.Find(cls.m_sComposition, otherSide) && otherSide != cls.m_sSideFactionKey)
				Complain(string.Format("kit file %1 is used by sides '%2' and '%3' - guns and clothes"
					+ " come from the side's roster, so give each side its own file", cls.m_sComposition,
					otherSide, cls.m_sSideFactionKey), said);
			sideOfFile.Set(cls.m_sComposition, cls.m_sSideFactionKey);

			array<string> held = heldBySide.Get(cls.m_sSideFactionKey);
			if (comp.m_aWeapons)
			{
				foreach (RK29_WeaponSlot slot : comp.m_aWeapons)
				{
					if (slot)
						ComplainIfSlotWrong(setup, cls, slot, gunTypes, gunsTaken, held, said);
				}
			}
			if (comp.m_aClothing)
			{
				array<string> takenHere = {};
				foreach (RK29_ClothingSlot worn : comp.m_aClothing)
				{
					if (!worn)
						continue;
					ComplainIfClothingSlotWrong(setup, cls, worn, clothesTypes, clothesTaken, held, said);
					ComplainIfTypeTakenTwice(cls, worn, takenHere, said);
					TallyWornStarts(cls, comp, worn, hits, misses);
				}
			}
		}

		foreach (string miss : misses)
		{
			if (!hits.Contains(miss))
				Complain(miss, said);
		}
		ComplainIfRosterOpticsUnused(setup, said);

		foreach (string gunType : gunTypes)
		{
			if (!gunsTaken.Contains(gunType))
				Warn(string.Format("no weapon slot takes the roster gun type '%1'", gunType), warned);
		}
		foreach (string clothesType : clothesTypes)
		{
			if (!clothesTaken.Contains(clothesType))
				Warn(string.Format("no clothing slot takes the roster clothes type '%1'", clothesType),
					warned);
		}

		foreach (string side : sides)
		{
			RK29_ClassSetup first = FirstClassOf(setup, side);
			if (!first || !first.m_aSideDefaultList)
				continue;
			array<string> sideHolds = heldBySide.Get(side);
			foreach (string startId : first.m_aSideDefaultList)
			{
				if (!sideHolds.Contains(startId))
					Complain(string.Format("side '%1' starts on '%2', which none of its kits has", side,
						startId), said);
			}
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 mistake(s) in the rosters' guns, clothes and"
				+ " sights, and the slots that take them", said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_ClassSetup FirstClassOf(notnull RK29_KitSetup setup, string side)
	{
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (cls && cls.m_sSideFactionKey == side)
				return cls;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSideGunsWrong(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, notnull array<string> outTypes, notnull array<string> said)
	{
		if (!cls.m_aSideGuns)
			return;

		array<string> own = {};
		foreach (RK29_SideGuns guns : cls.m_aSideGuns)
		{
			if (!guns)
				continue;
			string place = string.Format("side '%1' gun type '%2'", cls.m_sSideFactionKey, guns.m_sType);
			if (guns.m_sType == "")
				Complain(place + " has no m_sType, so no slot can ask for it", said);
			else if (own.Contains(guns.m_sType))
				Complain(place + " is written twice - only the first is read", said);
			own.Insert(guns.m_sType);
			if (!outTypes.Contains(guns.m_sType))
				outTypes.Insert(guns.m_sType);

			ComplainIfNoSuchGun(setup, guns.m_aGuns, place, said, true);
			ComplainIfNoSuchGun(setup, guns.m_aBadgeGuns, place, said);
			ComplainIfNoSuchGun(setup, guns.m_aDonorGuns, place, said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfNoSuchGun(notnull RK29_KitSetup setup, array<string> guns,
		string place, notnull array<string> said, bool noneAllowed = false)
	{
		if (!guns)
			return;

		foreach (string id : guns)
		{
			if (id == RK29_KitResolve.NONE_ENTRY && noneAllowed)
				continue;
			if (!setup.FindWeaponDef(id))
				Complain(string.Format("%1 names gun '%2', which is not in RK29_Weapons.conf", place, id),
					said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSlotWrong(notnull RK29_KitSetup setup, notnull RK29_ClassSetup cls,
		notnull RK29_WeaponSlot slot, notnull array<string> types, notnull array<string> outTaken,
		notnull array<string> outHeld, notnull array<string> said)
	{
		string place = string.Format("kit '%1' weapon slot '%2'", cls.m_sKitName, slot.m_sId);
		if (slot.m_sId == "")
			Complain(place + " has no m_sId", said);

		if (slot.m_aTypes)
		{
			foreach (string type : slot.m_aTypes)
			{
				if (type == RK29_KitResolve.NONE_ENTRY)
					continue;
				if (!types.Contains(type))
					Complain(string.Format("%1 takes gun type '%2', which no roster has", place, type), said);
				if (!outTaken.Contains(type))
					outTaken.Insert(type);
			}
		}
		ComplainIfNoSuchGun(setup, slot.m_aGuns, place, said, true);
		ComplainIfNoSuchGun(setup, slot.m_aBadgeGuns, place, said);
		ComplainIfNoSuchGun(setup, slot.m_aDonorGuns, place, said);

		RK29_SlotGuns made = RK29_SlotGuns.Make(slot, cls);
		ComplainIfGroupReserved(made, place, said);
		CollectWeaponIds(made, outHeld);
		array<string> seen = {};
		foreach (RK29_ChoiceEntryBase e : made.m_aEntries)
		{
			RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e);
			if (!gun)
				continue;
			if (seen.Contains(gun.m_sWeapon))
				Complain(string.Format("%1 has gun '%2' more than once - the first is kept, with its"
					+ " marks", place, gun.m_sWeapon), said);
			seen.Insert(gun.m_sWeapon);
		}
		if (made.m_aEntries.IsEmpty())
			Complain(place + " has no gun at all - to leave it empty on purpose, give it \"none\"", said);
		if (!slot.m_aDefaultList)
			return;

		foreach (string startId : slot.m_aDefaultList)
		{
			if (!RK29_SlotFill.Holds(made, startId))
				Complain(string.Format("%1 starts on '%2', which it does not hold", place, startId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSideClothesWrong(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, notnull array<string> outTypes, notnull array<string> said)
	{
		if (!cls.m_aSideClothes)
			return;

		array<string> own = {};
		foreach (RK29_SideClothes clothes : cls.m_aSideClothes)
		{
			if (!clothes)
				continue;
			string place = string.Format("side '%1' clothes type '%2'", cls.m_sSideFactionKey,
				clothes.m_sType);
			if (clothes.m_sType == "")
				Complain(place + " has no m_sType, so no slot can ask for it", said);
			else if (own.Contains(clothes.m_sType))
				Complain(place + " is written twice - only the first is read", said);
			own.Insert(clothes.m_sType);
			if (!outTypes.Contains(clothes.m_sType))
				outTypes.Insert(clothes.m_sType);

			ComplainIfNoSuchGarment(setup, clothes.m_aGarments, place, said, true);
			ComplainIfNoSuchGarment(setup, clothes.m_aDonorGarments, place, said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSideOpticsWrong(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, notnull array<string> said)
	{
		if (!cls.m_aSideOptics)
			return;

		array<string> seen = {};
		foreach (string id : cls.m_aSideOptics)
		{
			string place = string.Format("side '%1' m_aOptics", cls.m_sSideFactionKey);
			if (!setup.FindAttachmentDef(id))
				Complain(string.Format("%1 names sight '%2', which is not in RK29_Attachments.conf", place,
					id), said);
			else if (seen.Contains(id))
				Complain(string.Format("%1 names sight '%2' more than once", place, id), said);
			seen.Insert(id);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfRosterOpticsUnused(notnull RK29_KitSetup setup,
		notnull array<string> said)
	{
		foreach (RK29_ChoiceGroup g : setup.m_aChoiceGroups)
		{
			RK29_AttachmentGroup sights = RK29_AttachmentGroup.Cast(g);
			if (sights && sights.m_bEnabled && sights.m_bRosterOptics)
				return;
		}

		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls || !cls.m_aSideOptics || cls.m_aSideOptics.IsEmpty())
				continue;
			Complain("the rosters name sights, but no attachment list sets m_bRosterOptics, so no gun"
				+ " is offered them", said);
			return;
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
				Complain(string.Format("%1 names garment '%2', which is not in RK29_Garments.conf", place,
					id), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfClothingSlotWrong(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, notnull RK29_ClothingSlot slot, notnull array<string> types,
		notnull array<string> outTaken, notnull array<string> outHeld, notnull array<string> said)
	{
		string place = string.Format("kit '%1' clothing slot '%2'", cls.m_sKitName, slot.m_sSlot);
		if (slot.m_sSlot == "")
			Complain(place + " has no m_sSlot", said);
		else if (!RK29_MenuTileColumn.IsWornSlot(slot.m_sSlot))
			Complain(place + " is no place clothes go, so the menu never shows it", said);

		if (slot.m_aTypes)
		{
			foreach (string type : slot.m_aTypes)
			{
				if (type == RK29_KitResolve.NONE_ENTRY)
					continue;
				if (!types.Contains(type))
					Complain(string.Format("%1 takes clothes type '%2', which no roster has", place, type),
						said);
				if (!outTaken.Contains(type))
					outTaken.Insert(type);
			}
		}
		ComplainIfNoSuchGarment(setup, slot.m_aGarments, place, said, true);
		ComplainIfNoSuchGarment(setup, slot.m_aDonorGarments, place, said);

		RK29_SlotClothes made = RK29_SlotClothes.Make(slot, cls);
		ComplainIfGroupReserved(made, place, said);
		array<string> seen = {};
		foreach (RK29_ChoiceEntryBase e : made.m_aEntries)
		{
			RK29_EntryGarment garment = RK29_EntryGarment.Cast(e);
			if (!garment)
				continue;
			if (seen.Contains(garment.m_sGarment))
				Complain(string.Format("%1 has garment '%2' more than once - the first is kept, with its"
					+ " mark", place, garment.m_sGarment), said);
			seen.Insert(garment.m_sGarment);
			outHeld.Insert(garment.m_sGarment);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfTypeTakenTwice(notnull RK29_ClassSetup cls,
		notnull RK29_ClothingSlot slot, notnull array<string> taken, notnull array<string> said)
	{
		if (!slot.m_aTypes)
			return;

		foreach (string type : slot.m_aTypes)
		{
			if (type == RK29_KitResolve.NONE_ENTRY)
				continue;
			if (taken.Contains(type))
				Complain(string.Format("kit '%1' clothing slot '%2' takes clothes type '%3', which the kit"
					+ " already takes - a change or rule naming it reaches only the first", cls.m_sKitName,
					slot.m_sSlot, type), said);
			taken.Insert(type);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void TallyWornStarts(notnull RK29_ClassSetup cls, notnull RK29_KitComposition comp,
		notnull RK29_ClothingSlot slot, notnull array<string> hits, notnull array<string> misses)
	{
		if (!slot.m_aDefaultList)
			return;

		RK29_SlotClothes made = RK29_SlotClothes.Make(slot, cls);
		foreach (string startId : slot.m_aDefaultList)
		{
			TallyChange(string.Format("role '%1' clothing slot '%2' starts on '%3', which no kit saying"
				+ " so has there", comp.m_sRole, slot.m_sSlot, startId),
				RK29_SlotFill.Holds(made, startId), hits, misses);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifyWeaponSlots(notnull RK29_KitSetup setup,
		notnull map<string, ref array<RK29_WeaponDef>> reach)
	{
		array<string> said = {};
		array<string> warned = {};

		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
			if (!comp || !comp.m_aSlotGuns)
				continue;
			array<RK29_OverrideSubstitute> subs = {};
			RK29_KitResolve.CollectSubstitutions(cls, comp, setup, subs);
			foreach (RK29_SlotGuns slot : comp.m_aSlotGuns)
			{
				ComplainIfSlotSightsCompete(setup, cls, subs, slot, said);
			}
			WarnIfSlotKindsDropped(cls.m_sComposition, comp, warned);
		}

		WarnIfAttachmentsOfferedNowhere(setup, reach, warned);

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 mistake(s) in what the weapon slots offer"
				+ " to fit", said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSlotSightsCompete(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, notnull array<RK29_OverrideSubstitute> subs,
		notnull RK29_SlotGuns slot, notnull array<string> said)
	{
		array<RK29_WeaponDef> guns = {};
		CollectSlotDefs(setup, subs, slot, guns);
		foreach (RK29_WeaponDef wdef : guns)
		{
			array<string> named = {};
			CollectNamed(slot.m_aAttachments, named);
			array<string> sights = {};
			foreach (string gid : named)
			{
				string useId = SubstitutedOnGun(subs, wdef, gid);
				RK29_AttachmentGroup att = RK29_AttachmentGroup.Cast(setup.FindChoiceGroup(useId));
				if (att && att.m_bEnabled && att.m_bIsOpticsPoint && !sights.Contains(useId))
					sights.Insert(useId);
			}
			if (sights.Count() > 1)
				Complain(string.Format("kit '%1' weapon slot '%2' offers two sight lists, '%3' and"
					+ " '%4', on one gun - both want its one optic seat; offer one, and swap it for"
					+ " the other with an override's substitution where a kit needs the other",
					cls.m_sKitName, slot.m_sId, sights[0], sights[1]), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnIfSlotKindsDropped(ResourceName composition,
		notnull RK29_KitComposition comp, notnull array<string> warned)
	{
		array<ref RK29_KitComposition> chain = {};
		array<ResourceName> files = {};
		LoadAncestors(composition, chain, files);
		if (chain.IsEmpty())
			return;

		WarnIfKindsDropped(comp, composition, chain[0], warned);
		for (int k = 1, n = chain.Count(); k < n; k++)
		{
			WarnIfKindsDropped(chain[k - 1], files[k - 1], chain[k], warned);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnIfKindsDropped(notnull RK29_KitComposition child, ResourceName file,
		notnull RK29_KitComposition parent, notnull array<string> warned)
	{
		if (!child.m_aWeapons || !parent.m_aWeapons)
			return;

		int n = child.m_aWeapons.Count();
		if (parent.m_aWeapons.Count() < n)
			n = parent.m_aWeapons.Count();
		for (int i = 0; i < n; i++)
		{
			RK29_WeaponSlot mine = child.m_aWeapons[i];
			RK29_WeaponSlot inherited = parent.m_aWeapons[i];
			if (!mine || !inherited || !inherited.m_aAttachments)
				continue;

			array<string> dropped = {};
			foreach (string kind : inherited.m_aAttachments)
			{
				if (kind != "" && (!mine.m_aAttachments || !mine.m_aAttachments.Contains(kind)))
					dropped.Insert(kind);
			}
			if (!dropped.IsEmpty())
				Warn(string.Format("%1 writes the m_aAttachments of weapon slot '%2' with a bare"
					+ " brace, which replaces the lists it inherits and drops '%3' - put a \"+\""
					+ " before the brace to add a list, or swap one for another with an override's"
					+ " substitution", file, mine.m_sId, SCR_StringHelper.Join("', '", dropped)),
					warned);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnIfAttachmentsOfferedNowhere(notnull RK29_KitSetup setup,
		notnull map<string, ref array<RK29_WeaponDef>> reach, notnull array<string> warned)
	{
		array<string> offered = {};
		foreach (string groupId, array<RK29_WeaponDef> guns : reach)
		{
			RK29_ChoiceGroup reached = setup.FindChoiceGroup(groupId);
			if (reached && !guns.IsEmpty())
				CollectAttachmentIds(setup, reached, offered);
		}

		foreach (RK29_ChoiceGroup g : setup.m_aChoiceGroups)
		{
			RK29_AttachmentGroup att = RK29_AttachmentGroup.Cast(g);
			if (!att || !att.m_bEnabled)
				continue;

			array<RK29_EntryAttachment> rows = {};
			AppendAttachmentRows(att, rows);
			array<string> nowhere = {};
			foreach (RK29_EntryAttachment row : rows)
			{
				if (!offered.Contains(row.m_sAttachment) && !nowhere.Contains(row.m_sAttachment))
					nowhere.Insert(row.m_sAttachment);
			}
			if (!nowhere.IsEmpty())
				Warn(string.Format("attachment list '%1' holds '%2', which no kit offers on any gun"
					+ " - name the list in a weapon slot's m_aAttachments, or take the rows out",
					att.m_sId, SCR_StringHelper.Join("', '", nowhere)), warned);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddAttachmentReach(notnull RK29_KitSetup setup, string groupId,
		notnull RK29_WeaponDef wdef, notnull map<string, ref array<RK29_WeaponDef>> outReach)
	{
		RK29_AttachmentGroup att = RK29_AttachmentGroup.Cast(setup.FindChoiceGroup(groupId));
		if (!att || !att.m_bEnabled)
			return;

		array<RK29_WeaponDef> guns = outReach.Get(groupId);
		if (!guns)
		{
			guns = {};
			outReach.Set(groupId, guns);
		}
		if (!guns.Contains(wdef))
			guns.Insert(wdef);
	}

	//------------------------------------------------------------------------------------------------
	protected static void GunPrefabsOf(notnull RK29_WeaponDef wdef, notnull array<ResourceName> outPrefabs)
	{
		if (wdef.m_sPrefab != ResourceName.Empty)
			outPrefabs.Insert(wdef.m_sPrefab);
		if (!wdef.m_aPerFaction)
			return;

		foreach (RK29_WeaponFactionPrefab pf : wdef.m_aPerFaction)
		{
			if (pf && pf.m_sPrefab != ResourceName.Empty && !outPrefabs.Contains(pf.m_sPrefab))
				outPrefabs.Insert(pf.m_sPrefab);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool GunKeeps(notnull RK29_KitSetup setup, notnull RK29_WeaponDef wdef,
		ResourceName gun, notnull RK29_AttachmentDef adef)
	{
		return adef.m_sPrefab != ResourceName.Empty
			&& !RK29_KitCompose.WeaponRejectsAttachment(gun, adef.m_sPrefab)
			&& setup.FitRules().RefusingRule(adef, wdef.m_sId, wdef.m_sVersionOf) == "";
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnIfStartFlagsDead(notnull RK29_KitSetup setup,
		notnull map<string, ref array<RK29_WeaponDef>> reach, notnull array<string> said)
	{
		foreach (string groupId, array<RK29_WeaponDef> guns : reach)
		{
			RK29_ChoiceGroup g = setup.FindChoiceGroup(groupId);
			if (!g)
				continue;

			array<RK29_EntryAttachment> flagged = {};
			array<RK29_EntryAttachment> rows = {};
			CollectAttachmentRows(setup, g, rows);
			foreach (RK29_EntryAttachment row : rows)
			{
				if (row.m_bDefault)
					flagged.Insert(row);
			}

			for (int k = 1, n = flagged.Count(); k < n; k++)
			{
				if (!StartFlagWinsSomewhere(setup, flagged, k, guns))
					Warn(string.Format("attachment group '%1' flags '%2' as a start, but on every gun"
						+ " it reaches an earlier flagged row fits and wins - the flag does nothing",
						groupId, RK29_KitResolve.EntryIdOf(flagged[k])), said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool StartFlagWinsSomewhere(notnull RK29_KitSetup setup,
		notnull array<RK29_EntryAttachment> flagged, int k, notnull array<RK29_WeaponDef> guns)
	{
		RK29_AttachmentDef def = setup.FindAttachmentDef(flagged[k].m_sAttachment);
		if (!def || !RK29_KitCompose.PrefabReadable(def.m_sPrefab))
			return true;

		bool fitsAny = false;
		foreach (RK29_WeaponDef gun : guns)
		{
			array<ResourceName> prefabs = {};
			GunPrefabsOf(gun, prefabs);
			foreach (ResourceName prefab : prefabs)
			{
				if (!GunKeeps(setup, gun, prefab, def))
					continue;
				fitsAny = true;
				if (!EarlierStartCovers(setup, flagged, k, gun, prefab))
					return true;
			}
		}
		return !fitsAny;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool EarlierStartCovers(notnull RK29_KitSetup setup,
		notnull array<RK29_EntryAttachment> flagged, int k, notnull RK29_WeaponDef gun,
		ResourceName prefab)
	{
		array<string> covered = {};
		for (int i = 0; i < k; i++)
		{
			RK29_EntryAttachment earlier = flagged[i];
			RK29_AttachmentDef def = setup.FindAttachmentDef(earlier.m_sAttachment);
			if (!def || !RK29_KitCompose.PrefabReadable(def.m_sPrefab) || !GunKeeps(setup, gun, prefab, def))
				continue;
			if (!earlier.m_aFactionKeys || earlier.m_aFactionKeys.IsEmpty())
				return true;
			covered.InsertAll(earlier.m_aFactionKeys);
		}

		RK29_EntryAttachment row = flagged[k];
		if (!row.m_aFactionKeys || row.m_aFactionKeys.IsEmpty())
			return false;

		foreach (string key : row.m_aFactionKeys)
		{
			if (!covered.Contains(key))
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The wire RK29_TagRules sends splits on ':' and ';', so neither may sit in a tag or a role.
	protected static void VerifyTags(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		array<string> seen = {};
		foreach (RK29_TagDef def : setup.m_aTagDefs)
		{
			if (!def)
				continue;
			string place = "tag '" + def.m_sId + "'";
			if (seen.Contains(def.m_sId))
				Complain(place + " is written twice in the tag catalog", said);
			seen.Insert(def.m_sId);
			ComplainIfBadName(def.m_sId, place, said);
			ComplainIfBadExcepts(setup, def, place, said);
			if (!def.m_aAlsoReaches)
				continue;

			array<string> inside = {};
			if (def.m_aContains)
			{
				foreach (RK29_TagDef inner : def.m_aContains)
				{
					if (inner)
						RK29_KitTags.Expand(setup, inner.m_sId, inside);
				}
			}

			array<string> reached = {};
			foreach (string other : def.m_aAlsoReaches)
			{
				if (other == def.m_sId || !RK29_KitTags.IsKnown(setup, other))
				{
					Complain(string.Format("%1 also reaches '%2', which is not another tag", place, other), said);
					continue;
				}
				if (inside.Contains(other))
					Complain(string.Format("%1 also reaches '%2', which is inside it already", place, other), said);
				RK29_KitTags.Expand(setup, other, reached);
			}
			if (reached.Contains(def.m_sId))
				Complain(place + " reaches itself again through the tags it also reaches", said);
		}

		array<string> carried = {};
		foreach (RK29_WeaponDef weapon : setup.m_aWeaponDefs)
		{
			if (weapon)
				ComplainIfUnknownTags(setup, weapon.m_aTags, "gun '" + weapon.m_sId + "'", carried, said);
		}
		foreach (RK29_AttachmentDef att : setup.m_aAttachments)
		{
			if (att)
				ComplainIfUnknownTags(setup, att.m_aTags, "attachment '" + att.m_sId + "'", carried, said);
		}
		foreach (RK29_GarmentDef garment : setup.m_aGarments)
		{
			if (garment)
				ComplainIfUnknownTags(setup, garment.m_aTags, "garment '" + garment.m_sId + "'", carried, said);
		}
		foreach (RK29_ItemAlias alias : setup.m_aAliases)
		{
			if (alias)
				ComplainIfUnknownTags(setup, alias.m_aTags, "item '" + alias.m_sAlias + "'", carried, said);
		}
		foreach (RK29_Magazine magazine : setup.m_aMagazines)
		{
			if (magazine)
				ComplainIfUnknownTags(setup, magazine.m_aTags, "magazine '" + magazine.m_sId + "'",
					carried, said);
		}
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i];
			if (homes[i] == HOME_CATALOG)
				where = "catalog";
			ComplainIfRowTagsUnknown(setup, g, where, carried, said);
		}

		foreach (RK29_TagDef unused : setup.m_aTagDefs)
		{
			if (!unused || carried.Contains(unused.m_sId) || RK29_KitTags.IsBuiltIn(setup, unused.m_sId))
				continue;
			bool isGroup = (unused.m_aContains && !unused.m_aContains.IsEmpty())
				|| (unused.m_aAlsoReaches && !unused.m_aAlsoReaches.IsEmpty());
			if (!isGroup)
				Warn(string.Format("tag '%1' is on no gear, so switching it"
					+ " does nothing", unused.m_sId), said);
		}

		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls || cls.m_sComposition == ResourceName.Empty)
				continue;
			string role = RK29_KitTags.RoleOf(cls);
			if (role == "")
				Complain(string.Format("kit '%1' has no m_sRole, so no tag switch for a role"
					+ " reaches it", cls.m_sKitName), said);
			else
				ComplainIfBadName(role, "role '" + role + "'", said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfBadExcepts(notnull RK29_KitSetup setup, notnull RK29_TagDef def,
		string place, notnull array<string> said)
	{
		if (!def.m_aExcept || def.m_aExcept.IsEmpty())
			return;

		array<string> offAtStart = setup.OffAtStartTags();
		array<string> reached = {};
		RK29_KitTags.Expand(setup, def.m_sId, reached);
		bool anyOff = false;
		foreach (string tag : reached)
		{
			if (offAtStart.Contains(tag))
				anyOff = true;
		}
		if (!anyOff)
			Complain(place + " makes an exception, but neither it nor a tag inside it is off at start", said);

		foreach (RK29_TagExcept except : def.m_aExcept)
		{
			if (!except)
				continue;
			if (except.m_sFactionKey == "" && except.m_sRole == "" && except.m_sGun == "")
				Complain(place + " makes an exception for everybody - give it a side, a role or a gun", said);
			if (except.m_sFactionKey != "" && !RK29_KitTags.IsSide(setup, except.m_sFactionKey))
				Complain(string.Format("%1 makes an exception for '%2', which is not a side", place,
					except.m_sFactionKey), said);
			if (except.m_sRole != "" && !RK29_KitTags.IsRole(setup, except.m_sRole))
				Complain(string.Format("%1 makes an exception for '%2', which is not a role", place,
					except.m_sRole), said);
			if (except.m_sGun == "")
				continue;
			bool isGun = setup.FindWeaponDef(except.m_sGun) != null;
			bool isKind = HoldsGunType(setup, except.m_sGun);
			if (!isGun && !isKind)
				Complain(string.Format("%1 makes an exception for '%2', which is neither a gun nor a"
					+ " kind of gun", place, except.m_sGun), said);
			if (isGun && isKind)
				Complain(string.Format("%1 makes an exception for '%2', which is both a gun and a kind"
					+ " of gun - give the gun another id", place, except.m_sGun), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfBadName(string name, string place, notnull array<string> said)
	{
		string lower = name;
		lower.ToLower();
		if (name == "" || lower != name || name.Contains(RK29_TagRules.FIELD_SEPARATOR)
			|| name.Contains(RK29_TagRules.RULE_SEPARATOR) || name.Contains(" "))
			Complain(place + " needs a lower case name without spaces, '" + RK29_TagRules.FIELD_SEPARATOR
				+ "' or '" + RK29_TagRules.RULE_SEPARATOR + "'", said);
	}

	//------------------------------------------------------------------------------------------------
	//! The rows of a list, a gear set's variants among them.
	protected static void ComplainIfRowTagsUnknown(notnull RK29_KitSetup setup, RK29_ChoiceGroup g,
		string where, notnull array<string> carried, notnull array<string> said)
	{
		if (!g || !g.m_aEntries)
			return;

		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			if (!e)
				continue;
			string place = string.Format("%1 list '%2' row '%3'", where, g.m_sId, RK29_KitResolve.EntryIdOf(e));
			ComplainIfUnknownTags(setup, e.m_aTags, place, carried, said);

			RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e);
			if (!gearSet || !gearSet.m_aVariants)
				continue;
			foreach (RK29_GearSetVariant v : gearSet.m_aVariants)
			{
				if (v)
					ComplainIfUnknownTags(setup, v.m_aTags, place + " variant '" + v.m_sId + "'", carried, said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfUnknownTags(notnull RK29_KitSetup setup, array<string> tags,
		string place, notnull array<string> carried, notnull array<string> said)
	{
		if (!tags)
			return;

		foreach (string tag : tags)
		{
			if (!RK29_KitTags.IsKnown(setup, tag))
				Complain(string.Format("%1 has the tag '%2', which is not a tag", place, tag), said);
			if (!carried.Contains(tag))
				carried.Insert(tag);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Every gear set group, catalog and inline: what the resolver would read wrong without a word.
	//! The set's own inline groups get the ordinary group checks (budgets, wire ids, duplicates,
	//! faction keys, unloaded prefabs) through CollectInlineGroups; this is what only a set can get
	//! wrong.
	protected static void VerifyGearSets(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		array<string> warned = {};
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			if (homes[i] == HOME_CATALOG)
				ComplainIfGearSetGroupWrong(setup, g, "catalog", warned, said);
			else if (homes[i] == HOME_INLINE)
				ComplainIfGearSetGroupWrong(setup, g, inlineWhere[i], warned, said);
		}

		foreach (RK29_ClassSetup cls : setup.m_aClasses)
			ComplainIfSetGroupIdsCollide(setup, cls, said);

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 gear set authoring mistake(s)",
				said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! One pick list of gear sets. Inline group ids are checked across the whole list, not per set:
	//! the picks the menu clears on a switch, and the targets overrides name, are keyed by group id
	//! alone, so two sets writing one id inline would answer for each other. Collisions with the
	//! kit's own groups are ComplainIfSetGroupIdsCollide's.
	protected static void ComplainIfGearSetGroupWrong(notnull RK29_KitSetup setup, RK29_ChoiceGroup g,
		string where, notnull array<string> warned, notnull array<string> said)
	{
		if (!g || !RK29_GearSetGroup.Cast(g) || !g.m_bEnabled || !g.m_aEntries)
			return;

		map<string, string> inlineOwners = new map<string, string>();
		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			if (!e || !e.m_bEnabled)
				continue;

			RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e);
			if (!gearSet)
			{
				Complain(string.Format("gear set group '%1' (%2) holds an entry that"
					+ " is not a gear set - it can never issue anything", g.m_sId, where), said);
				continue;
			}
			if (gearSet.m_sId == "")
			{
				Complain(string.Format("gear set in '%1' (%2) has no id - its"
					+ " variant pick cannot be addressed", g.m_sId, where), said);
				continue;
			}

			string place = "gear set '" + gearSet.m_sId + "' (" + where + ")";
			array<string> ownIds = {};
			ComplainIfGearSetGroupsWrong(setup, gearSet, place, inlineOwners, ownIds, said);
			ComplainIfVariantsWrong(setup, gearSet, place, ownIds, said);

			string variantId = RK29_KitResolve.GearSetVariantIdOf(gearSet.m_sId);
			if (gearSet.m_aVariants && !gearSet.m_aVariants.IsEmpty() && setup.FindChoiceGroup(variantId))
				Warn(string.Format("%1: its variant pick '%2' is also a"
					+ " catalog group id - rename the set", place, variantId), warned);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The set's own group list: each element resolvable, named, and an ordinary carried-item group.
	//! `outIds` gets the id each element is offered under, for the variant checks.
	protected static void ComplainIfGearSetGroupsWrong(notnull RK29_KitSetup setup,
		notnull RK29_EntryGearSet gearSet, string place, notnull map<string, string> inlineOwners,
		notnull array<string> outIds, notnull array<string> said)
	{
		if (!gearSet.m_aGroups || gearSet.m_aGroups.IsEmpty())
		{
			Complain(string.Format("%1 has no groups - picking it issues nothing",
				place), said);
			return;
		}

		foreach (RK29_ItemGroup authored : gearSet.m_aGroups)
		{
			if (!authored)
				continue;

			string id = RK29_KitResolve.GearSetGroupIdOf(gearSet.m_sId, authored);
			if (outIds.Contains(id))
			{
				Complain(string.Format("%1 lists group '%2' twice - the second is"
					+ " never offered", place, id), said);
				continue;
			}
			outIds.Insert(id);

			RK29_ItemGroup def = authored;
			if (authored.RefId() != "")
			{
				def = RK29_ItemGroup.Cast(setup.FindChoiceGroup(authored.RefId()));
				if (!def)
				{
					Complain(string.Format("%1 names group '%2', which is not an item"
						+ " group in any catalog - it issues nothing", place, authored.RefId()), said);
					continue;
				}
			}
			else
			{
				ComplainIfInlineSetGroupNamedWrong(setup, authored, id, place, inlineOwners, said);
			}

			if (RK29_GarmentAttachmentGroup.Cast(def))
				Complain(string.Format("%1 group '%2' dresses a worn slot - a gear"
					+ " set issues carried items; dress the slot from the kit's clothing", place, id), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! An inline group's id is the only thing that addresses it, and the address space is the kit's.
	protected static void ComplainIfInlineSetGroupNamedWrong(notnull RK29_KitSetup setup,
		notnull RK29_ItemGroup authored, string id, string place,
		notnull map<string, string> inlineOwners, notnull array<string> said)
	{
		if (authored.m_sId == "")
		{
			Complain(string.Format("%1 has a group with no id - it is offered as"
				+ " '%2', and a second unnamed group would collide with it; write a full id", place, id),
				said);
			return;
		}

		string other;
		if (inlineOwners.Find(id, other))
		{
			Complain(string.Format("%1 and %2 both write group '%3' - overrides,"
				+ " exclusions and the reset on a switch reach both; give each its own id", place,
				other, id), said);
			return;
		}
		inlineOwners.Insert(id, place);

		if (setup.FindChoiceGroup(id))
			Complain(string.Format("%1 group '%2' shares its id with a catalog"
				+ " group - name the catalog group with an RK29_ItemGroupRef, or rename this one",
				place, id), said);
	}

	//------------------------------------------------------------------------------------------------
	//! A set's groups share the kit's id space. Where a set group and a kit group share an id, one copy
	//! is refused and every set or variant switch clears the other's picks too (RK29_LoadoutMenu.
	//! ClearGearSetPicks). Sets inside ONE pick list may share a reference: only one is ever picked.
	protected static void ComplainIfSetGroupIdsCollide(notnull RK29_KitSetup setup, RK29_ClassSetup cls,
		notnull array<string> said)
	{
		if (!cls)
			return;
		RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
		if (!comp)
			return;

		array<RK29_ChoiceGroup> groups = {};
		comp.Collect(groups);
		map<string, string> owners = new map<string, string>();
		foreach (RK29_ChoiceGroup g : groups)
		{
			RK29_ChoiceGroup kitDef = DefinitionOf(setup, g);
			if (kitDef && kitDef.m_bEnabled && !RK29_GearSetGroup.Cast(kitDef))
				owners.Set(kitDef.m_sId, "the kit");
		}

		foreach (RK29_ChoiceGroup h : groups)
		{
			RK29_ChoiceGroup listDef = DefinitionOf(setup, h);
			if (!RK29_GearSetGroup.Cast(listDef) || !listDef.m_bEnabled || !listDef.m_aEntries)
				continue;

			array<string> listIds = {};
			foreach (RK29_ChoiceEntryBase e : listDef.m_aEntries)
			{
				RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e);
				if (!gearSet || !gearSet.m_bEnabled || gearSet.m_sId == "")
					continue;
				if (gearSet.m_aVariants && !gearSet.m_aVariants.IsEmpty())
					listIds.Insert(RK29_KitResolve.GearSetVariantIdOf(gearSet.m_sId));
				RK29_KitResolve.GearSetGroupIdsOf(gearSet, listIds, false);
			}

			foreach (string id : listIds)
			{
				string other;
				if (!owners.Find(id, other))
					continue;
				Complain(string.Format("kit '%1': gear set group '%2' offers group '%3',"
					+ " which %4 also offers - one copy is refused and every set or variant switch clears"
					+ " the other's picks; give the set's group its own id", cls.m_sKitName, listDef.m_sId,
					id, other), said);
			}
			foreach (string taken : listIds)
				owners.Set(taken, "gear set group '" + listDef.m_sId + "'");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A variant's adjustments are fenced to its set's groups by construction (RK29_KitResolve.
	//! OfferGearSetGroups), so one aimed anywhere else is silently a no-op at resolve time. Named
	//! here instead.
	protected static void ComplainIfVariantsWrong(notnull RK29_KitSetup setup,
		notnull RK29_EntryGearSet gearSet, string place, notnull array<string> setIds,
		notnull array<string> said)
	{
		if (!gearSet.m_aVariants)
			return;

		array<string> reachable = {};
		reachable.Copy(setIds);
		if (gearSet.m_aGroups)
		{
			foreach (RK29_ItemGroup authored : gearSet.m_aGroups)
			{
				RK29_ChoiceGroup def = DefinitionOf(setup, authored);
				if (!def || !def.m_aIncludeGroups)
					continue;
				foreach (string includeId : def.m_aIncludeGroups)
				{
					if (!reachable.Contains(includeId))
						reachable.Insert(includeId);
				}
			}
		}

		array<RK29_GearSetVariant> seen = {};
		foreach (RK29_GearSetVariant v : gearSet.m_aVariants)
		{
			if (!v)
				continue;
			if (v.m_sId == "")
			{
				Complain(string.Format("%1 has a variant without an id - a pick"
					+ " cannot name it", place), said);
				continue;
			}
			if (!v.m_bEnabled)
				continue;
			bool twice = false;
			foreach (RK29_GearSetVariant earlier : seen)
			{
				if (earlier.m_sId == v.m_sId && RK29_KitResolve.FactionsOverlap(earlier, v))
					twice = true;
			}
			if (twice)
			{
				Complain(string.Format("%1 has two variants named '%2' for one"
					+ " faction - the second is never offered", place, v.m_sId), said);
				continue;
			}
			seen.Insert(v);

			string variantPlace = place + " variant '" + v.m_sId + "'";
			ComplainIfVariantContentsWrong(setup, gearSet, v, variantPlace, reachable, said);
			if (!v.m_aAdjust)
				continue;
			foreach (RK29_OverrideAdjust adj : v.m_aAdjust)
			{
				if (adj)
					ComplainIfVariantAdjustWrong(setup, gearSet, adj, variantPlace, reachable, said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Does the set group offered under `groupId` author a row of this id? True where the answer
	//! cannot be known from the authoring alone - an include merges rows in at resolve time - so
	//! only a certain miss is named.
	protected static bool SetGroupHasRow(notnull RK29_KitSetup setup,
		notnull RK29_EntryGearSet gearSet, string groupId, string entryId, bool noneCounts)
	{
		foreach (RK29_ItemGroup authored : gearSet.m_aGroups)
		{
			if (!authored || RK29_KitResolve.GearSetGroupIdOf(gearSet.m_sId, authored) != groupId)
				continue;

			RK29_ChoiceGroup def = DefinitionOf(setup, authored);
			if (!def || !def.m_aEntries || (def.m_aIncludeGroups && !def.m_aIncludeGroups.IsEmpty()))
				return true;

			foreach (RK29_ChoiceEntryBase e : def.m_aEntries)
			{
				if (!e || (RK29_EntryNone.Cast(e) && !noneCounts))
					continue;
				if (RK29_KitResolve.EntryIdOf(e) == entryId)
					return true;
			}
			return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfVariantContentsWrong(notnull RK29_KitSetup setup,
		notnull RK29_EntryGearSet gearSet, notnull RK29_GearSetVariant variant, string place,
		notnull array<string> setIds, notnull array<string> said)
	{
		if (!variant.m_aContents)
			return;

		foreach (RK29_OverrideContents change : variant.m_aContents)
		{
			if (!change)
				continue;
			if (!setIds.Contains(change.m_sGroup))
			{
				Complain(string.Format("%1 changes '%2', which is not one of this gear set's own groups"
					+ " - it never applies", place, change.m_sGroup), said);
				continue;
			}
			if (ComplainIfContentsMalformed(change, place, said))
				continue;
			if (change.m_aRemove)
			{
				foreach (string goneId : change.m_aRemove)
				{
					if (!SetGroupHasRow(setup, gearSet, change.m_sGroup, goneId, true))
						Complain(string.Format("%1 removes '%2' from '%3', which does not hold it", place,
							goneId, change.m_sGroup), said);
				}
			}
			if (change.m_aDefaultList && (!change.m_aAdd || change.m_aAdd.IsEmpty()))
			{
				foreach (string startId : change.m_aDefaultList)
				{
					if (!SetGroupHasRow(setup, gearSet, change.m_sGroup, startId, true))
						Complain(string.Format("%1 starts '%2' on '%3', which it does not hold", place,
							change.m_sGroup, startId), said);
				}
			}
			if (!change.m_aAdd)
				continue;
			foreach (string what : change.m_aAdd)
			{
				string weaponId, listId, entryId;
				RK29_KitResolve.SplitTarget(what, weaponId, listId, entryId);
				if (what != RK29_KitResolve.NONE_ENTRY && !setup.FindChoiceGroup(listId))
					Complain(string.Format("%1 adds '%2', which names no catalog list", place, what), said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfVariantAdjustWrong(notnull RK29_KitSetup setup,
		notnull RK29_EntryGearSet gearSet, notnull RK29_OverrideAdjust adj, string place,
		notnull array<string> setIds, notnull array<string> said)
	{
		string weaponId, groupId, entryId;
		RK29_KitResolve.SplitTarget(adj.m_sTarget, weaponId, groupId, entryId);
		if (weaponId != "" || !setIds.Contains(groupId))
		{
			Complain(string.Format("%1 adjusts '%2', which is not one of this gear"
				+ " set's own groups (a variant reaches nothing else, its own variant pick included,"
				+ " and takes no weapon axis) - it never applies", place, adj.m_sTarget), said);
			return;
		}

		if (adj.m_iMax == 0)
		{
			Complain(string.Format("%1 sets '%2' to a max of 0 - take it out with"
				+ " m_aContents instead", place, adj.m_sTarget), said);
			return;
		}

		if (entryId == "" || SetGroupHasRow(setup, gearSet, groupId, entryId, adj.m_bDefault))
			return;

		Complain(string.Format("%1 adjusts '%2', but group '%3' has no row '%4' -"
			+ " it never applies", place, adj.m_sTarget, groupId, entryId), said);
	}

	//------------------------------------------------------------------------------------------------
	//! Every gear set the kit's composition can offer, through its own gear set groups and the
	//! catalog groups they reference.
	protected static void CollectKitGearSets(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, notnull array<RK29_EntryGearSet> outSets)
	{
		RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
		if (!comp)
			return;

		array<RK29_ChoiceGroup> groups = {};
		comp.Collect(groups);
		foreach (RK29_ChoiceGroup g : groups)
		{
			RK29_ChoiceGroup def = DefinitionOf(setup, g);
			if (!RK29_GearSetGroup.Cast(def) || !def.m_aEntries)
				continue;
			foreach (RK29_ChoiceEntryBase e : def.m_aEntries)
			{
				RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e);
				if (gearSet && gearSet.m_sId != "")
					outSets.Insert(gearSet);
			}
		}

		array<RK29_Override> overrides = {};
		RK29_KitResolve.CollectOverrides(cls, comp, setup, overrides);
		array<RK29_ChoiceEntryBase> added = {};
		CollectAddedEntries(setup, overrides, added);
		foreach (RK29_ChoiceEntryBase addedEntry : added)
		{
			RK29_EntryGearSet addedSet = RK29_EntryGearSet.Cast(addedEntry);
			if (addedSet && addedSet.m_sId != "" && !outSets.Contains(addedSet))
				outSets.Insert(addedSet);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Whether a target names the variant pick a gear set synthesizes, for some set this kit can
	//! offer. Such a group is in no catalog and no composition, like a gun's ammunition.
	protected static bool IsGearSetVariantGroup(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, string groupId)
	{
		array<RK29_EntryGearSet> sets = {};
		CollectKitGearSets(setup, cls, sets);
		foreach (RK29_EntryGearSet gearSet : sets)
		{
			if (gearSet.m_aVariants && !gearSet.m_aVariants.IsEmpty()
				&& RK29_KitResolve.GearSetVariantIdOf(gearSet.m_sId) == groupId)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The inline group a gear set this kit can offer writes under this id, else null. A set's
	//! reference names a catalog group, which the catalog lookup answers for.
	protected static RK29_ChoiceGroup FindGearSetInlineGroup(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, string groupId)
	{
		array<RK29_EntryGearSet> sets = {};
		CollectKitGearSets(setup, cls, sets);
		foreach (RK29_EntryGearSet gearSet : sets)
		{
			if (!gearSet.m_aGroups)
				continue;
			foreach (RK29_ItemGroup authored : gearSet.m_aGroups)
			{
				if (authored && authored.RefId() == ""
					&& RK29_KitResolve.GearSetGroupIdOf(gearSet.m_sId, authored) == groupId)
					return authored;
			}
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Every prefab the config names that does not load this session, once each, and where it is
	//! named. The kit config may name content from any mod, dependency or not: the resolver leaves
	//! out whatever does not load (RK29_KitResolve.IsEntryUnloaded), silently, so this list is the
	//! one place a mod left off the server's mod list - or a mistyped GUID, which looks the same -
	//! shows. Also warms RK29_KitCompose.PrefabReadable, so no offer build pays the first loads.
	protected static void ReportUnloadedContent(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<ResourceName> seen = {};
		int unloaded = 0;

		foreach (RK29_ItemAlias alias : setup.m_aAliases)
		{
			if (!alias || !alias.m_aPerFaction)
				continue;
			foreach (RK29_ItemAliasEntry aliasEntry : alias.m_aPerFaction)
			{
				if (aliasEntry)
					unloaded += ReportIfUnloaded(aliasEntry.m_sPrefab, "alias '" + alias.m_sAlias + "'", seen);
			}
		}

		foreach (RK29_Magazine magazine : setup.m_aMagazines)
		{
			if (!magazine)
				continue;
			string magazineWhere = "magazine '" + magazine.m_sId + "'";
			unloaded += ReportIfUnloaded(magazine.m_sPrefab, magazineWhere, seen);
			if (!magazine.m_aColours)
				continue;
			foreach (RK29_MagazineColour painted : magazine.m_aColours)
			{
				if (painted)
					unloaded += ReportIfUnloaded(painted.m_sPrefab, magazineWhere + " in "
						+ painted.m_sColour, seen);
			}
		}

		foreach (RK29_AttachmentDef adef : setup.m_aAttachments)
		{
			if (adef)
				unloaded += ReportIfUnloaded(adef.m_sPrefab, "attachment '" + adef.m_sId + "'", seen);
		}

		foreach (RK29_GarmentDef gdef : setup.m_aGarments)
		{
			if (gdef)
				unloaded += ReportIfUnloaded(gdef.m_sPrefab, "garment '" + gdef.m_sId + "'", seen);
		}

		foreach (RK29_WeaponDef wdef : setup.m_aWeaponDefs)
		{
			if (!wdef)
				continue;
			string weaponWhere = "weapon '" + wdef.m_sId + "'";
			unloaded += ReportIfUnloaded(wdef.m_sPrefab, weaponWhere, seen);
			if (wdef.m_aPerFaction)
			{
				foreach (RK29_WeaponFactionPrefab pf : wdef.m_aPerFaction)
				{
					if (pf)
						unloaded += ReportIfUnloaded(pf.m_sPrefab, weaponWhere, seen);
				}
			}
		}

		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			if (homes[i] == HOME_CATALOG)
				unloaded += ReportGroupIfUnloaded(g, "catalog", seen);
			else if (homes[i] == HOME_INLINE)
				unloaded += ReportGroupIfUnloaded(g, inlineWhere[i], seen);
		}

		if (unloaded > 0)
			Print(string.Format("[RK29] %1 prefab(s) the kit config names are not loaded this"
				+ " session - every entry offering one is left out of every kit. Expected when the"
				+ " mod supplying them is not on the server's mod list; otherwise the GUID is wrong",
				unloaded), LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! The literal prefabs of one group's entries. Alias and weapon entries resolve
	//! through the catalogs swept above. Parked authoring is skipped - it is not offered either way.
	protected static int ReportGroupIfUnloaded(RK29_ChoiceGroup g, string where,
		notnull array<ResourceName> seen)
	{
		if (!g || !g.m_bEnabled || !g.m_aEntries)
			return 0;

		int unloaded = 0;
		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			if (!e || !e.m_bEnabled)
				continue;
			RK29_EntryItem item = RK29_EntryItem.Cast(e);
			if (item)
				unloaded += ReportIfUnloaded(item.m_sPrefab, where + " group '" + g.m_sId + "'", seen);
		}
		return unloaded;
	}

	//------------------------------------------------------------------------------------------------
	//! 1 and one line the first time an unloadable prefab is met, 0 otherwise. An empty name is not
	//! an unloaded one.
	protected static int ReportIfUnloaded(ResourceName prefab, string where,
		notnull array<ResourceName> seen)
	{
		if (prefab == ResourceName.Empty || seen.Contains(prefab))
			return 0;
		seen.Insert(prefab);

		if (RK29_KitCompose.PrefabReadable(prefab))
			return 0;

		Print(string.Format("[RK29] not loaded, not offered - %1 (%2)", prefab, where),
			LogLevel.NORMAL);
		return 1;
	}

	//------------------------------------------------------------------------------------------------
	//! Authored ids ride the pick wire ("group=entry:count;...") and the saved-kit record
	//! ("format|kit|picks|name"), neither of which escapes them, so a reserved character in one
	//! splits a pick or a record in two and the kit silently loses it. Per position: kit names "|";
	//! group ids ";" "=" "|"; entry ids ";" ":" "|". Player-typed kit names are escaped, not linted.
	protected static void VerifyWireIds(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (cls)
				ComplainIfReserved("kit name", cls.m_sKitName, "|", "roster", said);
		}

		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i];
			if (homes[i] == HOME_CATALOG)
				where = "catalog";
			ComplainIfGroupReserved(g, where, said);
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 id(s) hold a character the pick wire"
				+ " reserves", said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfGroupReserved(RK29_ChoiceGroup g, string where,
		notnull array<string> said)
	{
		if (!g)
			return;

		ComplainIfReserved("group id", g.m_sId, ";=|", where, said);
		if (g.m_sId.IndexOf(":") >= 0 || g.m_sId.IndexOf("/") >= 0)
			Complain(string.Format("%1 group id '%2' holds ':' or '/', which a path like"
				+ " 'gun:list/entry' cuts on - no override or exclusion can name it", where, g.m_sId), said);
		if (!g.m_aEntries)
			return;

		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			if (e)
				ComplainIfReserved("entry id", RK29_KitResolve.EntryIdOf(e), ";:|",
					where + " '" + g.m_sId + "'", said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One complaint per id, naming the first reserved character found.
	protected static void ComplainIfReserved(string what, string id, string reserved, string where,
		notnull array<string> said)
	{
		for (int i = 0, n = reserved.Length(); i < n; i++)
		{
			string c = reserved.Get(i);
			if (id.IndexOf(c) < 0)
				continue;

			Complain(string.Format("%1 %2 '%3' holds '%4', which the pick wire"
				+ " reserves - saved kits and applies would split it", where, what, id, c), said);
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A garment-attachment group names two slots, and an empty one fails silently: no garment slot
	//! routes its rows to the equipment map, where a helmet attachment never equips; no slot on the
	//! garment makes them carried items, where night vision does nothing. And a kit offering one must
	//! dress the garment slot it rides on, or EnforceGarmentSlots greys the whole group with nothing
	//! to name.
	protected static void VerifyGarmentAttachments(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			if (homes[i] == HOME_CATALOG)
				ComplainIfHalfAddressed(g, "catalog", said);
			else if (homes[i] == HOME_INLINE)
				ComplainIfHalfAddressed(g, inlineWhere[i], said);
		}

		foreach (RK29_ClassSetup cls : setup.m_aClasses)
			ComplainIfHostUndressed(setup, cls, said);

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 garment-attachment group(s) cannot be worn"
				+ " as written", said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifyGarmentRows(notnull RK29_KitSetup setup,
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
			if (homes[i] == HOME_INLINE)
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
						Complain(place + " names neither a garment nor only a per-faction alias -"
							+ " a garment worn by every side is written once in RK29_Garments.conf"
							+ " and the row names it", said);
					continue;
				}

				if (!worn)
					Complain(place + " names a garment in a list nobody wears - garment rows belong"
						+ " in garment-attachment lists, what is worn in the roster's m_aClothes", said);
				else if (!setup.FindGarmentDef(garment.m_sGarment))
					Complain(string.Format("%1 names the garment '%2', which RK29_Garments.conf does"
						+ " not have", place, garment.m_sGarment), said);

				if (item.m_sPrefab != ResourceName.Empty || item.m_sAlias != ""
					|| item.m_sType != "")
					Complain(place + " states a prefab, alias or type beside its garment -"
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

		Complain(string.Format("%1 garment-attachment group '%2' lacks a garment"
			+ " slot or a slot on it - nothing in it can be worn", where, on.m_sId), said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfHostUndressed(notnull RK29_KitSetup setup, RK29_ClassSetup cls,
		notnull array<string> said)
	{
		if (!cls)
			return;
		RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
		if (!comp)
			return;

		array<RK29_ChoiceGroup> groups = {};
		comp.Collect(groups);

		foreach (RK29_ChoiceGroup g : groups)
		{
			RK29_GarmentAttachmentGroup on = RK29_GarmentAttachmentGroup.Cast(DefinitionOf(setup, g));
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

			Complain(string.Format("kit '%1' offers garment-attachment group '%2'"
				+ " on slot %3 but dresses nothing there - every row in it will be greyed",
				cls.m_sKitName, on.m_sId, on.m_sGarmentSlot), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The definition behind a composition element: the catalog group a *Ref names, else itself.
	protected static RK29_ChoiceGroup DefinitionOf(notnull RK29_KitSetup setup, RK29_ChoiceGroup g)
	{
		if (!g)
			return null;
		if (g.RefId() != "")
			return setup.FindChoiceGroup(g.RefId());
		return g;
	}

	//------------------------------------------------------------------------------------------------
	//! One group is one seat. An attachment group's seat is derived from its entries, so an
	//! author cannot name the wrong one - but can name two, and a list holding an optic and a
	//! bayonet has no single seat: SharesSeatWith would call it a sibling of both points at once.
	//! Asked per weapon, since "same seat" has no meaning without one: the optics group offers
	//! carry-handle and AK dovetail sights together and is coherent, so each weapon is run only
	//! against the entries it does not refuse.
	protected static void VerifyAttachmentSeats(notnull RK29_KitSetup setup,
		notnull map<string, ref array<RK29_WeaponDef>> reach, notnull map<string, string> standsIn,
		notnull map<string, ref array<string>> gunKinds)
	{
		array<string> said = {};
		array<string> warned = {};
		foreach (string gid, array<RK29_WeaponDef> reached : reach)
		{
			RK29_AttachmentGroup att = RK29_AttachmentGroup.Cast(setup.FindChoiceGroup(gid));
			array<string> ids = {};
			CollectAttachmentIds(setup, att, ids);
			foreach (RK29_WeaponDef wdef : reached)
			{
				// a per-faction weapon id is two guns wearing one name, and each answers for itself
				array<ResourceName> guns = {};
				GunPrefabsOf(wdef, guns);
				string replaced = standsIn.Get(wdef.m_sId + ":" + gid);
				array<string> kinds = gunKinds.Get(wdef.m_sId);
				foreach (ResourceName gun : guns)
				{
					// the harm is entirely in SharesSeatWith, whose only callers clear a sibling
					// group's pick - with no sibling on either seat there is nothing to misfire.
					// The SVD is the live case: RHS bolts slot_akOptics beside the rifle's own
					// Dovetail.
					array<string> siblingSeats = {};
					SeatsOfOtherGroups(setup, wdef, kinds, gid, replaced, gun, siblingSeats);
					ComplainIfTwoSeats(setup, wdef, gid, gun, ids, siblingSeats, said);
				}
			}
		}
		WarnIfStartFlagsDead(setup, reach, warned);

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 attachment group(s) ask about TWO"
				+ " seats on one weapon. A group is ONE point: picking in it bares its sibling"
				+ " tiers on that point, and the inspection screen offers it wherever any entry"
				+ " fits. Split the odd entries into a group of their own", said.Count()),
				LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! Every seat, on this gun, that some other attachment group of the same weapon takes. Read
	//! off the lists every slot reaching the gun names rather than an offer; a group a role swaps
	//! in is asked against the weapon's other groups, never against the one it replaces.
	protected static void SeatsOfOtherGroups(notnull RK29_KitSetup setup,
		notnull RK29_WeaponDef wdef, array<string> groupIds, string exceptGroupId,
		string replacedGroupId, ResourceName gun, notnull array<string> outSeats)
	{
		if (!groupIds)
			return;

		RK29_AttachmentGroup asked = RK29_AttachmentGroup.Cast(setup.FindChoiceGroup(exceptGroupId));
		foreach (string gid : groupIds)
		{
			if (gid == exceptGroupId || gid == replacedGroupId)
				continue;
			RK29_AttachmentGroup other = RK29_AttachmentGroup.Cast(setup.FindChoiceGroup(gid));
			if (!other || !other.m_bEnabled)
				continue;
			if (asked && asked.m_bIsOpticsPoint && other.m_bIsOpticsPoint)
				continue;

			array<string> ids = {};
			CollectAttachmentIds(setup, other, ids);
			foreach (string aid : ids)
			{
				RK29_AttachmentDef adef = setup.FindAttachmentDef(aid);
				if (!adef || !GunKeeps(setup, wdef, gun, adef))
					continue;

				array<string> seats = {};
				RK29_KitCompose.SeatsTakenOn(gun, adef.m_sPrefab, seats);
				foreach (string s : seats)
				{
					if (!outSeats.Contains(s))
						outSeats.Insert(s);
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! By the same MountFits-both-ways test RK29_ResolvedGroup.SharesSeatWith uses, so what this
	//! predicts and what clears a sibling's pick at runtime cannot disagree.
	protected static bool AnySeatShared(notnull array<string> a, notnull array<string> b)
	{
		foreach (string mine : a)
		{
			foreach (string theirs : b)
			{
				if (RK29_KitCompose.MountFits(mine, theirs)
					|| RK29_KitCompose.MountFits(theirs, mine))
					return true;
			}
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! One ERROR when two of this group's entries take seats with nothing in common on this
	//! gun. The first entry that seats anywhere is the anchor, so the first disagreement is the
	//! whole story.
	protected static void ComplainIfTwoSeats(notnull RK29_KitSetup setup, notnull RK29_WeaponDef wdef,
		string groupId, ResourceName gun,
		notnull array<string> attachmentIds, notnull array<string> siblingSeats,
		notnull array<string> said)
	{
		string anchorId;
		array<string> anchorSeats = {};

		foreach (string aid : attachmentIds)
		{
			array<string> seats = {};
			RK29_AttachmentDef adef = setup.FindAttachmentDef(aid);
			// exactly what PruneUnmountable keeps - what this gun refuses is not this group's
			// fault
			if (!adef || !GunKeeps(setup, wdef, gun, adef))
				continue;

			RK29_KitCompose.SeatsTakenOn(gun, adef.m_sPrefab, seats);
			if (seats.IsEmpty())
				continue;

			if (anchorSeats.IsEmpty())
			{
				anchorId = aid;
				foreach (string first : seats)
				{
					anchorSeats.Insert(first);
				}
				continue;
			}

			// through AnySeatShared, not string equality: SharesSeatWith asks MountFits both
			// ways, so an exact seat-name compare would call a pair distinct that the runtime
			// treats as one
			if (AnySeatShared(anchorSeats, seats))
				continue;

			// two seats, but nothing else on this gun speaks for either - see the caller. A later
			// entry may still collide with the anchor, so keep looking.
			if (!AnySeatShared(anchorSeats, siblingSeats) && !AnySeatShared(seats, siblingSeats))
				continue;

			Complain(string.Format("attachment group '%1' asks about two"
				+ " seats on weapon '%2': '%3' takes %4 while '%5' takes %6",
				groupId, wdef.m_sId, anchorId, anchorSeats[0], aid, seats[0]), said);
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Its own entries, then those of the groups it includes - one level, parked entries skipped,
	//! exactly as ResolveGroup merges them. No faction filter: the gun refuses a wrong-faction
	//! entry anyway.
	protected static void CollectAttachmentIds(notnull RK29_KitSetup setup,
		notnull RK29_ChoiceGroup g, notnull array<string> outIds)
	{
		array<RK29_EntryAttachment> rows = {};
		CollectAttachmentRows(setup, g, rows);
		foreach (RK29_EntryAttachment row : rows)
		{
			if (!outIds.Contains(row.m_sAttachment))
				outIds.Insert(row.m_sAttachment);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectAttachmentRows(notnull RK29_KitSetup setup,
		notnull RK29_ChoiceGroup g, notnull array<RK29_EntryAttachment> outRows)
	{
		AppendAttachmentRows(g, outRows);

		if (!g.m_aIncludeGroups)
			return;
		foreach (string includeId : g.m_aIncludeGroups)
		{
			RK29_ChoiceGroup inc = setup.FindChoiceGroup(includeId);
			if (!inc || !inc.m_bEnabled || (inc.m_aIncludeGroups && !inc.m_aIncludeGroups.IsEmpty()))
				continue;
			AppendAttachmentRows(inc, outRows);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void AppendAttachmentRows(notnull RK29_ChoiceGroup g,
		notnull array<RK29_EntryAttachment> outRows)
	{
		if (!g.m_aEntries)
			return;

		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			RK29_EntryAttachment att = RK29_EntryAttachment.Cast(e);
			if (att && att.m_bEnabled && att.m_sAttachment != "")
				outRows.Insert(att);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! An exclusion naming a group that does not exist can never fire, and the dangerous half is the
	//! block side. Only the group is checked, not the entry: entries are filtered by faction long
	//! before an exclusion runs, so a missing entry is the normal state for half of them.
	//! An exclusion that blocks a weapon runs before the weapons are chosen (RK29_KitResolve.BuildOffer),
	//! so its trigger must be a kit-level group: one a weapon owns does not exist yet.
	protected static void VerifyExclusions(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		array<string> warned = {};
		array<string> weaponOwned = {};
		CollectWeaponOwnedIds(setup, weaponOwned);
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
			if (!comp || !comp.m_aExclusions)
				continue;

			string place = "kit '" + cls.m_sKitName + "' exclusion";
			foreach (RK29_Exclusion exclusion : comp.m_aExclusions)
			{
				if (!exclusion)
					continue;
				ComplainIfNoSuchGroup(setup, cls, exclusion.m_sWhen, "watches", said);
				ComplainIfNoneTargetIsWrong(setup, cls, exclusion.m_sWhen, "watches", false, said);
				ComplainIfExclusionCannotFire(setup, cls, comp, exclusion, said);
				WarnIfGunAxisAmbiguous(setup, place, exclusion.m_sWhen, warned);

				array<string> targets = {};
				bool allowOnly = ExclusionTargetsOf(exclusion, targets);
				if ((exclusion.m_sBlock == "") != allowOnly)
				{
					Complain(string.Format("kit '%1' exclusion on '%2' must say what"
						+ " it blocks or what it allows only, one of the two", cls.m_sKitName,
						exclusion.m_sWhen), said);
					continue;
				}
				foreach (string aimed : targets)
				{
					ComplainIfNoSuchGroup(setup, cls, aimed, "rules on", said);
					if (!allowOnly)
						ComplainIfNoneTargetIsWrong(setup, cls, aimed, "blocks", true, said);
					ComplainIfAimedTooLate(setup, cls, comp, weaponOwned, exclusion.m_sWhen, aimed,
						said);
					WarnIfGunAxisAmbiguous(setup, place, aimed, warned);
				}
			}
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 exclusion(s) cannot fire as written",
				said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! What an exclusion reaches for, true where that is a list of what it leaves.
	protected static bool ExclusionTargetsOf(notnull RK29_Exclusion exclusion,
		notnull array<string> outTargets)
	{
		if (exclusion.m_aAllowOnly && !exclusion.m_aAllowOnly.IsEmpty())
		{
			foreach (string path : exclusion.m_aAllowOnly)
				outTargets.Insert(path);
			return true;
		}
		if (exclusion.m_sBlock != "")
			outTargets.Insert(exclusion.m_sBlock);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfAimedTooLate(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, notnull RK29_KitComposition comp,
		notnull array<string> weaponOwned, string when, string aimed, notnull array<string> said)
	{
		if (IsWeaponGroupTarget(setup, comp, aimed)
			&& (IsWeaponOwnedTarget(setup, weaponOwned, when)
			|| IsGearSetOwnedTarget(setup, cls, when)))
			Complain(string.Format("kit '%1' exclusion on '%2' reaches '%3': a"
				+ " weapon can only be ruled out by a KIT-LEVEL choice; its trigger is a group"
				+ " a weapon or gear set brings, which exists only after the weapons are chosen",
				cls.m_sKitName, when, aimed), said);
		if (IsGearSetChoiceTarget(setup, cls, aimed))
			Complain(string.Format("kit '%1' exclusion on '%2' reaches '%3': a gear"
				+ " set and its variant are answered before exclusions run, so the ruled-out one's"
				+ " items are still issued - take it out with an override's m_aContents instead",
				cls.m_sKitName, when, aimed), said);
	}

	//------------------------------------------------------------------------------------------------
	//! Does a path name a gear set pick or a variant pick? RK29_KitResolve.PullGearSetOwnedGroups
	//! answers both before the late EnforceExclusions, and picks the set's groups and the variant's
	//! changes from those answers. The set's own groups are ordinary targets.
	protected static bool IsGearSetChoiceTarget(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, string path)
	{
		string weaponId, groupId, entryId;
		RK29_KitResolve.SplitTarget(path, weaponId, groupId, entryId);
		if (RK29_GearSetGroup.Cast(FindAuthoredGroup(setup, cls, groupId)))
			return true;

		return IsGearSetVariantGroup(setup, cls, groupId);
	}

	//------------------------------------------------------------------------------------------------
	//! Does a path name a group only a gear set brings - one of its groups or its variant pick? Both
	//! join the offer after the weapon-blocking exclusions have run.
	protected static bool IsGearSetOwnedTarget(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, string path)
	{
		string weaponId, groupId, entryId;
		RK29_KitResolve.SplitTarget(path, weaponId, groupId, entryId);
		array<RK29_EntryGearSet> sets = {};
		CollectKitGearSets(setup, cls, sets);
		array<string> ids = {};
		foreach (RK29_EntryGearSet gearSet : sets)
			RK29_KitResolve.GearSetGroupIdsOf(gearSet, ids);
		return ids.Contains(groupId);
	}

	//------------------------------------------------------------------------------------------------
	//! Two shapes of exclusion that pass the group checks and still never do what they say. A threshold
	//! above zero on an EXCLUSIVE or weapon source: such a source holds at most one, so "over 1"
	//! never fires (EnforceExclusions counts it as 0 or 1). An exclusion blocking its own trigger: the block
	//! zeroes the count that fired it, so it flips off again on the next resolve.
	protected static void ComplainIfExclusionCannotFire(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, notnull RK29_KitComposition comp, notnull RK29_Exclusion exclusion,
		notnull array<string> said)
	{
		string whenWeapon, whenGroup, whenEntry, blockWeapon, blockGroup, blockEntry;
		RK29_KitResolve.SplitTarget(exclusion.m_sWhen, whenWeapon, whenGroup, whenEntry);
		RK29_KitResolve.SplitTarget(exclusion.m_sBlock, blockWeapon, blockGroup, blockEntry);

		if (exclusion.m_iOver > 0 && SourceIsExclusive(setup, comp, whenGroup))
			Complain(string.Format("kit '%1' exclusion on '%2' asks for more"
				+ " than %3 of an EXCLUSIVE choice, which holds at most one - the exclusion can never"
				+ " fire; use 0", cls.m_sKitName, exclusion.m_sWhen, exclusion.m_iOver), said);
		if (whenGroup != "" && whenGroup == blockGroup && SameGunAxis(setup, whenWeapon, blockWeapon)
			&& (whenEntry == "" || blockEntry == "" || whenEntry == blockEntry)
			&& (blockEntry != RK29_KitResolve.NONE_ENTRY || whenEntry == RK29_KitResolve.NONE_ENTRY))
			Complain(string.Format("kit '%1' exclusion '%2 blocks %3' blocks its own"
				+ " trigger, so it undoes itself on the next resolve",
				cls.m_sKitName, exclusion.m_sWhen, exclusion.m_sBlock), said);
		if (!exclusion.m_aAllowOnly)
			return;

		foreach (string path : exclusion.m_aAllowOnly)
		{
			string keptWeapon, keptGroup, keptEntry;
			RK29_KitResolve.SplitTarget(path, keptWeapon, keptGroup, keptEntry);
			if (keptGroup != whenGroup || !SameGunAxis(setup, keptWeapon, whenWeapon))
				continue;
			Complain(string.Format("kit '%1' exclusion on '%2' allows only '%3', in"
				+ " the very list that triggers it, so it can undo itself", cls.m_sKitName,
				exclusion.m_sWhen, path), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Whether a group id resolves to a source that holds at most one answer: a weapon group, an
	//! attachment group, or an item group of kind EXCLUSIVE. False for an unknown id - the group
	//! check already complained about that.
	protected static bool SourceIsExclusive(notnull RK29_KitSetup setup,
		notnull RK29_KitComposition comp, string groupId)
	{
		RK29_ChoiceGroup def = FindExclusionGroup(setup, comp, groupId);
		if (!def)
			return false;
		if (RK29_SlotGuns.Cast(def) || RK29_AttachmentGroup.Cast(def))
			return true;
		RK29_ItemGroup item = RK29_ItemGroup.Cast(def);
		return item && item.m_eKind == RK29_EChoiceKind.EXCLUSIVE;
	}

	//------------------------------------------------------------------------------------------------
	//! An exclusion's group by id: a catalog group, else one the kit authors inline. Null when neither.
	protected static RK29_ChoiceGroup FindExclusionGroup(notnull RK29_KitSetup setup,
		notnull RK29_KitComposition comp, string groupId)
	{
		if (groupId == "")
			return null;

		RK29_ChoiceGroup def = setup.FindChoiceGroup(groupId);
		if (def)
			return def;

		RK29_SlotClothes clothes = comp.FindClothes(groupId);
		if (clothes)
			return clothes;

		array<RK29_ChoiceGroup> groups = {};
		comp.Collect(groups);
		foreach (RK29_ChoiceGroup g : groups)
		{
			if (g && g.RefId() == "" && g.m_sId == groupId)
				return g;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether an exclusion target names one of the kit's weapon slots.
	protected static bool IsWeaponGroupTarget(notnull RK29_KitSetup setup,
		notnull RK29_KitComposition comp, string path)
	{
		string weaponId, groupId, entryId;
		RK29_KitResolve.SplitTarget(path, weaponId, groupId, entryId);
		return RK29_SlotGuns.Cast(FindExclusionGroup(setup, comp, groupId)) != null;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether an exclusion target names a group that only a weapon brings into the offer: spelled with
	//! a weapon prefix, listed in a kit weapon slot's m_aAttachments (or substituted in for one of
	//! those), or a gun's ammunition.
	protected static bool IsWeaponOwnedTarget(notnull RK29_KitSetup setup,
		notnull array<string> weaponOwned, string path)
	{
		string weaponId, groupId, entryId;
		RK29_KitResolve.SplitTarget(path, weaponId, groupId, entryId);
		if (weaponId != "")
			return true;
		if (IsAmmoList(setup, groupId))
			return true;
		return weaponOwned.Contains(groupId);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectWeaponOwnedIds(notnull RK29_KitSetup setup,
		notnull array<string> outIds)
	{
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
			if (!comp || !comp.m_aSlotGuns)
				continue;
			foreach (RK29_SlotGuns slot : comp.m_aSlotGuns)
			{
				foreach (string kind : slot.m_aAttachments)
				{
					if (kind != "" && !outIds.Contains(kind))
						outIds.Insert(kind);
				}
			}
		}

		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			array<RK29_OverrideSubstitute> subs = {};
			RK29_KitResolve.CollectSubstitutions(cls, RK29_KitCompose.LoadComposition(cls.m_sComposition),
				setup, subs);
			foreach (RK29_OverrideSubstitute sub : subs)
			{
				if (sub.m_sReplaceWith == "" || outIds.Contains(sub.m_sReplaceWith))
					continue;
				string subWeapon, subGroup, subEntry;
				RK29_KitResolve.SplitTarget(sub.m_sTarget, subWeapon, subGroup, subEntry);
				if (subWeapon != "" || outIds.Contains(subGroup))
					outIds.Insert(sub.m_sReplaceWith);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfNoSuchGroup(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, string path, string role, notnull array<string> said)
	{
		string weaponId, groupId, entryId;
		RK29_KitResolve.SplitTarget(path, weaponId, groupId, entryId);
		if (groupId == "")
		{
			Complain(string.Format("kit '%1' %2 '%3', which names no group"
				+ " at all", cls.m_sKitName, role, path), said);
			return;
		}

		if (IsAmmoList(setup, groupId) || FindAuthoredGroup(setup, cls, groupId)
			|| IsGearSetVariantGroup(setup, cls, groupId))
			return;

		Complain(string.Format("kit '%1' %2 group '%3', which this kit never"
			+ " offers - it can never take effect",
			cls.m_sKitName, role, groupId), said);
	}

	//------------------------------------------------------------------------------------------------
	//! The authored definition a target names: a catalog group, one the kit declares inline, or one
	//! a gear set the kit can offer declares inline. All are legal targets. Null when the kit offers
	//! no such group. A *Ref names a catalog group, which the catalog lookup already answers for, so
	//! refs are skipped.
	protected static RK29_ChoiceGroup FindAuthoredGroup(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, string groupId)
	{
		RK29_ChoiceGroup found = setup.FindChoiceGroup(groupId);
		if (found)
			return found;

		RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
		if (!comp)
			return null;

		RK29_SlotClothes clothes = comp.FindClothes(groupId);
		if (clothes)
			return clothes;

		array<RK29_ChoiceGroup> groups = {};
		comp.Collect(groups);
		foreach (RK29_ChoiceGroup g : groups)
		{
			if (g && g.RefId() == "" && g.m_sId == groupId)
				return g;
		}
		return FindGearSetInlineGroup(setup, cls, groupId);
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_EntryNone FindNoneEntry(notnull RK29_ChoiceGroup def, string factionKey)
	{
		RK29_ItemGroup item = RK29_ItemGroup.Cast(def);
		if (item && item.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
			return null;
		if (!def.m_aEntries || RK29_GearSetGroup.Cast(def))
			return null;

		foreach (RK29_ChoiceEntryBase e : def.m_aEntries)
		{
			RK29_EntryNone noneEntry = RK29_EntryNone.Cast(e);
			if (!noneEntry || !noneEntry.m_bEnabled)
				continue;
			if (RK29_KitResolve.EntryServesFaction(noneEntry, factionKey))
				return noneEntry;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HoldsARow(notnull RK29_ChoiceGroup def)
	{
		if (def.m_aIncludeGroups && !def.m_aIncludeGroups.IsEmpty())
			return true;
		if (!def.m_aEntries)
			return false;

		foreach (RK29_ChoiceEntryBase e : def.m_aEntries)
		{
			if (e && !RK29_EntryNone.Cast(e))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifyNoneEntries(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> sides = {};
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (cls && cls.m_sSideFactionKey != "" && !sides.Contains(cls.m_sSideFactionKey))
				sides.Insert(cls.m_sSideFactionKey);
		}

		array<string> said = {};
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i] + " group";
			if (homes[i] == HOME_CATALOG)
				where = "catalog";
			ComplainIfNoneWrong(setup, g, where, sides, said);
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 None entry mistake(s)", said.Count()),
				LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfNoneWrong(notnull RK29_KitSetup setup, RK29_ChoiceGroup g,
		string where, notnull array<string> sides, notnull array<string> said)
	{
		if (!g || !g.m_bEnabled || !g.m_aEntries || RK29_GearSetGroup.Cast(g))
			return;

		bool holdsNone = false;
		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			RK29_EntryNone noneEntry = RK29_EntryNone.Cast(e);
			if (!noneEntry || !noneEntry.m_bEnabled)
				continue;
			holdsNone = true;

			if (noneEntry.m_sId != "" || noneEntry.m_sDisplayName != ""
				|| noneEntry.m_bDonorOnly)
				Complain(string.Format("%1 '%2': its None entry sets an id,"
					+ " name or donor mark - None only reads the faction keys, and on an"
					+ " attachment the default flag", where, g.m_sId), said);
		}
		if (!holdsNone)
			return;

		RK29_ItemGroup item = RK29_ItemGroup.Cast(g);
		if (item && item.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
		{
			Complain(string.Format("%1 '%2' is counted or budgeted, so its None"
				+ " entry does nothing - take zero of each row instead", where, g.m_sId), said);
			return;
		}

		// the others name their start, see VerifyStarts
		if (!RK29_AttachmentGroup.Cast(g))
			return;

		foreach (string side : sides)
		{
			RK29_EntryNone offered = FindNoneEntry(g, side);
			if (!offered)
				continue;

			bool holdsRow = false;
			if (offered.m_bDefault && FlagsADefault(g, side, holdsRow))
				Complain(string.Format("%1 '%2' flags both None and an entry as the"
					+ " default for %3 - clear one of them", where, g.m_sId, side), said);
			if (offered.m_bDefault || StatesAStart(setup, g, side))
				continue;

			Complain(string.Format("%1 '%2' allows None but flags no default for"
				+ " %3, so it starts on None without saying so - flag None or the entry it should"
				+ " start on", where, g.m_sId, side), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifyStarts(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i] + " group";
			if (homes[i] == HOME_CATALOG)
				where = "catalog";
			ComplainIfStartWrong(setup, g, where, said);
		}

		foreach (RK29_WeaponDef def : setup.m_aWeaponDefs)
		{
			if (def && def.m_eType == RK29_EGunType.NONE)
				Complain("weapon '" + def.m_sId + "' has no m_eType, which says where it is listed", said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifySorting(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		array<string> listIds = {};
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			if (!g)
				continue;
			if (homes[i] == HOME_INLINE && inlineWhere[i].IndexOf("gear set") == 0)
				continue;
			if (g.m_sId != "")
				listIds.Insert(g.m_sId);
		}
		VerifySectionOrder(setup, listIds, said);

		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i] + " group";
			if (homes[i] == HOME_CATALOG)
				where = "catalog";
			ComplainIfSortWrong(g, where, said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifySectionOrder(notnull RK29_KitSetup setup,
		notnull array<string> listIds, notnull array<string> said)
	{
		if (!setup.m_aSectionOrder || !setup.m_aSectionOrder.Contains(RK29_KitResolve.GUN_SECTIONS))
		{
			Complain("m_aSectionOrder in RK29_KitSetup.conf does not name '"
				+ RK29_KitResolve.GUN_SECTIONS + "', so nothing can sit above the guns", said);
			return;
		}

		if (setup.FindChoiceGroup(RK29_KitResolve.GUN_SECTIONS))
			Complain("a list has the id '" + RK29_KitResolve.GUN_SECTIONS
				+ "', which m_aSectionOrder uses for the gun tiles", said);

		array<string> seen = {};
		foreach (string id : setup.m_aSectionOrder)
		{
			if (seen.Contains(id))
				Complain("m_aSectionOrder names '" + id + "' twice", said);
			seen.Insert(id);

			if (id != RK29_KitResolve.GUN_SECTIONS && !listIds.Contains(id))
				Complain("m_aSectionOrder names '" + id + "', which is not a list anywhere", said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A sort that cannot read the rows would leave them as written without a word.
	protected static void ComplainIfSortWrong(RK29_ChoiceGroup g, string where,
		notnull array<string> said)
	{
		if (!g || g.RefId() != "")
			return;

		string reads;
		if (g.m_eSort == RK29_ESort.GUN_TYPE && !RK29_SlotGuns.Cast(g))
			reads = "guns";
		else if (g.m_eSort == RK29_ESort.ZOOM && !RK29_AttachmentGroup.Cast(g))
			reads = "sights";
		else if (g.m_eSort == RK29_ESort.STORAGE)
			reads = "the Back clothing slot, on its own";

		if (reads != "")
			Complain(string.Format("%1 '%2' is sorted by %3, which only reads %4", where, g.m_sId,
				typename.EnumToString(RK29_ESort, g.m_eSort), reads), said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfStartWrong(notnull RK29_KitSetup setup, RK29_ChoiceGroup g,
		string where, notnull array<string> said)
	{
		if (!g || g.RefId() != "")
			return;

		string place = string.Format("%1 '%2'", where, g.m_sId);
		bool names = g.m_aDefaultList && !g.m_aDefaultList.IsEmpty();
		if (RK29_AttachmentGroup.Cast(g))
		{
			if (names)
				Complain(place + " sets m_aDefaultList - attachments flag the row with m_bDefault"
					+ " instead", said);
			return;
		}

		if (g.m_aEntries)
		{
			foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
			{
				if (e)
					ComplainIfRowStartWrong(e, place + " row '" + RK29_KitResolve.EntryIdOf(e) + "'", said);
			}
		}
		if (!names)
			return;

		RK29_ItemGroup item = RK29_ItemGroup.Cast(g);
		if (item && item.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
		{
			Complain(place + " sets m_aDefaultList, but in a list of amounts the amounts say it", said);
			return;
		}

		foreach (string startId : g.m_aDefaultList)
		{
			if (!HoldsId(setup, g, startId))
				Complain(string.Format("%1 starts on '%2', which it does not hold", place, startId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfRowStartWrong(notnull RK29_ChoiceEntryBase e, string place,
		notnull array<string> said)
	{
		if (e.m_bDefault)
			Complain(place + " sets m_bDefault - name it in the list's m_aDefaultList instead, or in a"
				+ " list of amounts set its m_iDefault", said);

		RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e);
		if (!gearSet || !gearSet.m_aVariants)
			return;

		array<string> variantIds = {};
		foreach (RK29_GearSetVariant v : gearSet.m_aVariants)
		{
			if (!v)
				continue;
			variantIds.Insert(v.m_sId);
			if (v.m_bDefault)
				Complain(string.Format("%1 variant '%2' sets m_bDefault - name it in the gear set's"
					+ " m_aVariantDefaultList instead", place, v.m_sId), said);
		}

		if (!gearSet.m_aVariantDefaultList || gearSet.m_aVariantDefaultList.IsEmpty())
		{
			if (variantIds.Count() > 1)
				Complain(place + " does not say which variant it starts on - set m_aVariantDefaultList", said);
			return;
		}
		foreach (string startId : gearSet.m_aVariantDefaultList)
		{
			if (!variantIds.Contains(startId))
				Complain(string.Format("%1 starts on variant '%2', which it does not have", place,
					startId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HoldsId(notnull RK29_KitSetup setup, notnull RK29_ChoiceGroup g, string id)
	{
		if (g.m_aEntries)
		{
			foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
			{
				if (e && RK29_KitResolve.EntryIdOf(e) == id)
					return true;
			}
		}
		if (!g.m_aIncludeGroups || id == RK29_KitResolve.NONE_ENTRY)
			return false;

		foreach (string includeId : g.m_aIncludeGroups)
		{
			RK29_ChoiceGroup inc = setup.FindChoiceGroup(includeId);
			if (!inc || !inc.m_aEntries)
				continue;
			foreach (RK29_ChoiceEntryBase incEntry : inc.m_aEntries)
			{
				if (incEntry && RK29_KitResolve.EntryIdOf(incEntry) == id)
					return true;
			}
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool StatesAStart(notnull RK29_KitSetup setup, notnull RK29_ChoiceGroup g,
		string side)
	{
		bool holdsRow = false;
		if (FlagsADefault(g, side, holdsRow))
			return true;
		if (!g.m_aIncludeGroups)
			return !holdsRow;

		foreach (string includeId : g.m_aIncludeGroups)
		{
			RK29_ChoiceGroup inc = setup.FindChoiceGroup(includeId);
			if (inc && inc.m_bEnabled && FlagsADefault(inc, side, holdsRow))
				return true;
		}
		return !holdsRow;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool FlagsADefault(notnull RK29_ChoiceGroup g, string side, inout bool holdsRow)
	{
		if (!g.m_aEntries)
			return false;

		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			if (!e || !e.m_bEnabled || RK29_EntryNone.Cast(e))
				continue;
			if (!RK29_KitResolve.EntryServesFaction(e, side))
				continue;
			holdsRow = true;
			if (e.m_bDefault)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! None has no bounds, so an adjust naming it does nothing unless it sets m_bDefault.
	protected static void ComplainIfAdjustTargetsNone(notnull RK29_ClassSetup cls, string path,
		notnull array<string> said)
	{
		string weaponId, groupId, entryId;
		RK29_KitResolve.SplitTarget(path, weaponId, groupId, entryId);
		if (entryId != RK29_KitResolve.NONE_ENTRY)
			return;

		if (weaponId == "")
			Complain(string.Format("kit '%1' adjusts '%2', but None has no"
				+ " numbers to change - to start on it or take it out of '%3', use m_aDefaultList or"
				+ " m_aRemove in m_aContents",
				cls.m_sKitName, path, groupId), said);
		else
			Complain(string.Format("kit '%1' adjusts '%2', but None has no"
				+ " numbers to change - m_aContents cannot reach a gun's list, so to drop None from"
				+ " '%3' swap the list with m_aSubstitute",
				cls.m_sKitName, path, groupId), said);
	}

	//------------------------------------------------------------------------------------------------
	//! "<group>/none" addresses the bare answer rather than a row (RK29_KitResolve.NONE_ENTRY).
	//! Two ways to write it and mean nothing, both silent at runtime because None carries no entry
	//! to fall back on: naming it on a group that offers no None, and blocking it on a group whose
	//! only answer it is. The near-miss is worth the check on its own - "optics_none" is a GROUP,
	//! "optics/none" is this, and they are one character apart.
	protected static void ComplainIfNoneTargetIsWrong(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, string path, string role, bool mustHoldRow,
		notnull array<string> said)
	{
		string weaponId, groupId, entryId;
		RK29_KitResolve.SplitTarget(path, weaponId, groupId, entryId);
		if (entryId != RK29_KitResolve.NONE_ENTRY)
			return;

		// a group this kit never offers is ComplainIfNoSuchGroup's complaint, not a second one
		RK29_ChoiceGroup def = FindAuthoredGroup(setup, cls, groupId);
		if (!def)
			return;

		bool allowsNone = FindNoneEntry(def, cls.m_sSideFactionKey) != null;
		bool holdsRow = HoldsARow(def);
		RK29_ResolvedGroup offered = FindOwnGroup(setup, cls, weaponId, groupId);
		if (offered)
		{
			allowsNone = offered.m_bAllowEmpty;
			holdsRow = !offered.m_aEntries.IsEmpty() || offered.m_bShed;
		}

		if (!allowsNone)
		{
			Complain(string.Format("kit '%1' %2 '%3', but group '%4' offers no"
				+ " None to address - give it an RK29_EntryNone, or the rule can never take effect",
				cls.m_sKitName, role, path, groupId), said);
			return;
		}

		if (mustHoldRow && !holdsRow)
			Complain(string.Format("kit '%1' blocks '%2', but group '%3' has no"
				+ " entries, so None is its whole offer - blocking it leaves the group with no legal"
				+ " answer", cls.m_sKitName, path, groupId), said);
	}

	//------------------------------------------------------------------------------------------------
	//! Every list written down: the catalog's, then those written inline.
	protected static void CollectAllLists(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> outLists, notnull array<string> outHomes,
		notnull array<string> outInlineWhere)
	{
		foreach (RK29_ChoiceGroup g : setup.m_aChoiceGroups)
		{
			if (!g)
				continue;
			outLists.Insert(g);
			outHomes.Insert(HOME_CATALOG);
			outInlineWhere.Insert("");
		}

		array<RK29_ChoiceGroup> inlineGroups = {};
		array<string> inlineWhere = {};
		CollectInlineGroups(setup, inlineGroups, inlineWhere);
		foreach (int i, RK29_ChoiceGroup inlined : inlineGroups)
		{
			outLists.Insert(inlined);
			outHomes.Insert(HOME_INLINE);
			outInlineWhere.Insert(inlineWhere[i]);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Every group authored somewhere other than a catalog's top level, with where at the same index
	//! ("kit 'x' inline", "gear set 'tow'"): what a kit writes inline, and what a gear set writes
	//! inline - in a catalog's gear set group or a kit's. *Refs are skipped: they carry no entries
	//! and their targets are swept with the catalogs.
	protected static void CollectInlineGroups(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> outGroups, notnull array<string> outWhere)
	{
		foreach (RK29_ChoiceGroup catalogGroup : setup.m_aChoiceGroups)
			CollectGearSetInlineGroups(catalogGroup, outGroups, outWhere);

		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
			if (!comp)
				continue;
			array<RK29_ChoiceGroup> groups = {};
			comp.Collect(groups);
			foreach (RK29_ChoiceGroup g : groups)
			{
				if (!g || g.RefId() != "" || RK29_SlotGuns.Cast(g) || RK29_SlotClothes.Cast(g))
					continue;
				outGroups.Insert(g);
				outWhere.Insert("kit '" + cls.m_sKitName + "' inline");
				CollectGearSetInlineGroups(g, outGroups, outWhere);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The groups the gear sets of one gear set group write inline.
	protected static void CollectGearSetInlineGroups(RK29_ChoiceGroup g,
		notnull array<RK29_ChoiceGroup> outGroups, notnull array<string> outWhere)
	{
		if (!RK29_GearSetGroup.Cast(g) || !g.m_aEntries)
			return;

		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e);
			if (!gearSet || !gearSet.m_aGroups)
				continue;
			foreach (RK29_ItemGroup setGroup : gearSet.m_aGroups)
			{
				if (!setGroup || setGroup.RefId() != "")
					continue;
				outGroups.Insert(setGroup);
				outWhere.Insert("gear set '" + gearSet.m_sId + "'");
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Faction keys are free text and a misspelt one fails silently - the entry is offered to
	//! nobody, survivable with two factions and not with four. The known set is whatever the
	//! rosters declare; an empty key means every faction.
	protected static void ComplainIfUnknownFaction(RK29_ChoiceGroup g, notnull array<string> known,
		string where, notnull array<string> said)
	{
		if (!g || !g.m_aEntries)
			return;

		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			if (!e || !e.m_aFactionKeys)
				continue;

			foreach (string key : e.m_aFactionKeys)
			{
				if (key == "" || known.Contains(key))
					continue;

				Complain(string.Format("%1 group '%2' entry '%3' names"
					+ " faction '%4', which no roster declares - it will be offered to nobody",
					where, g.m_sId, RK29_KitResolve.EntryIdOf(e), key), said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool SameGunAxis(notnull RK29_KitSetup setup, string a, string b)
	{
		if (a == b)
			return true;

		if (a == "" || b == "")
			return false;

		return RK29_KitResolve.WeaponVersionOf(setup, a) == b
			|| RK29_KitResolve.WeaponVersionOf(setup, b) == a;
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifyVersions(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		VerifyVersionFamilies(setup, setup.m_aWeaponVersions, "weapon", said);
		VerifyVersionFamilies(setup, setup.m_aAttachmentVersions, "attachment", said);
		VerifyVersionFamilies(setup, setup.m_aGarmentVersions, "garment", said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifyVersionFamilies(notnull RK29_KitSetup setup,
		array<ref RK29_VersionFamily> families, string kind, notnull array<string> said)
	{
		if (!families)
			return;

		map<string, string> familyOf = new map<string, string>();
		foreach (RK29_VersionFamily family : families)
		{
			if (!family)
				continue;

			string main = family.m_sMain;
			if (main == "")
			{
				Complain(string.Format("a %1 version family names no m_sMain", kind), said);
				continue;
			}

			string place = string.Format("the %1 versions of '%2'", kind, main);
			RK29_GearDef mainDef = RK29_Versions.FindGear(setup, kind, main);
			if (!mainDef)
				Complain(string.Format("%1: the %2 catalog has no '%3'", place, kind, main), said);

			ClaimVersionId(kind, main, main, familyOf, said);
			if (!family.m_aVersions || family.m_aVersions.IsEmpty())
			{
				Complain(place + " list no other version, so there is no pick", said);
				continue;
			}

			array<string> names = {};
			if (family.m_sMainName != "")
				names.Insert(family.m_sMainName);

			RK29_WeaponDef mainGun = RK29_WeaponDef.Cast(mainDef);
			foreach (RK29_Version version : family.m_aVersions)
			{
				if (!version)
					continue;

				string id = version.m_sId;
				if (id == "")
				{
					Complain(place + " have a version with no m_sId", said);
					continue;
				}

				if (id == main)
				{
					Complain(string.Format("%1 list '%2' as a version of itself", place, main), said);
					continue;
				}

				RK29_GearDef def = RK29_Versions.FindGear(setup, kind, id);
				if (!def)
					Complain(string.Format("%1 list '%2', which the %3 catalog does not have", place, id,
						kind), said);

				ClaimVersionId(kind, id, main, familyOf, said);

				RK29_WeaponDef gun = RK29_WeaponDef.Cast(def);
				if (gun && mainGun && mainGun.m_eType != gun.m_eType)
					Complain(string.Format("%1 list '%2', a different kind of gun - the list shows them"
						+ " as one row", place, id), said);

				if (version.m_sName == "")
					continue;

				if (names.Contains(version.m_sName))
					Complain(string.Format("%1 call two versions '%2'", place, version.m_sName), said);
				else
					names.Insert(version.m_sName);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ClaimVersionId(string kind, string id, string main,
		notnull map<string, string> familyOf, notnull array<string> said)
	{
		string holder;
		if (!familyOf.Find(id, holder))
		{
			familyOf.Insert(id, main);
			return;
		}

		Complain(string.Format("%1 '%2' is in the versions of both '%3' and '%4' - a version cannot have"
			+ " versions, and the first one wins", kind, id, holder, main), said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifyAmmo(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		ComplainIfMagazinesWrong(setup, said);
		ComplainIfMagazineGroupsWrong(setup, said);
		ComplainIfSharedListsWrong(setup, said);
		array<string> loads = {};
		ComplainIfAmountsWrong(setup, loads, said);
		ComplainIfGunAmmoWrong(setup, said);

		array<string> askedLoads = {};
		array<string> checkedOffers = {};
		array<string> handedOut = {};
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (cls)
				ComplainIfKitAmmoWrong(setup, cls, loads, askedLoads, checkedOffers, handedOut, said);
		}
		foreach (string load : loads)
		{
			if (!askedLoads.Contains(load))
				Warn(string.Format("RK29_AmmoLoads.conf has amounts for load '%1', which no kit has", load),
					said);
		}
		ComplainIfSideMagazinesWrong(setup, handedOut, said);

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 ammunition mistake(s)", said.Count()),
				LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfMagazinesWrong(notnull RK29_KitSetup setup,
		notnull array<string> said)
	{
		array<string> grouped = {};
		foreach (RK29_MagazineGroup magazines : setup.m_aMagazineGroups)
		{
			if (magazines && magazines.m_aMagazines)
				grouped.InsertAll(magazines.m_aMagazines);
		}

		array<string> seen = {};
		foreach (RK29_Magazine magazine : setup.m_aMagazines)
		{
			if (!magazine)
				continue;
			string place = "magazine '" + magazine.m_sId + "'";
			ComplainIfBadName(magazine.m_sId, place, said);
			ComplainIfReserved("magazine id", magazine.m_sId, ";:|/", place, said);
			if (magazine.m_sId == RK29_KitResolve.NONE_ENTRY)
				Complain(place + " has the name lists use for nothing at all", said);
			if (seen.Contains(magazine.m_sId))
				Complain(place + " is written twice", said);
			seen.Insert(magazine.m_sId);
			if (magazine.m_sPrefab == ResourceName.Empty)
				Complain(place + " names no prefab", said);
			if (magazine.m_iCountsAs < 1)
				Complain(place + " counts for less than one", said);
			ComplainIfColoursWrong(magazine, place, said);
			if (!grouped.Contains(magazine.m_sId))
				Warn(place + " is in no magazine group", said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfMagazineGroupsWrong(notnull RK29_KitSetup setup,
		notnull array<string> said)
	{
		array<string> named = {};
		CollectNamedGroups(setup, named);

		array<string> seen = {};
		foreach (RK29_MagazineGroup magazines : setup.m_aMagazineGroups)
		{
			if (!magazines)
				continue;
			string place = "magazine group '" + magazines.m_sId + "'";
			ComplainIfBadName(magazines.m_sId, place, said);
			if (seen.Contains(magazines.m_sId))
				Complain(place + " is written twice", said);
			seen.Insert(magazines.m_sId);
			if (magazines.m_sItemType != "")
				ComplainIfNoSuchType(setup, magazines.m_sItemType, place, said);
			if (magazines.m_sAmmoRow != "" && !setup.FindAmmoRow(magazines.m_sAmmoRow))
				Complain(string.Format("%1 has the ammunition row '%2', which RK29_AmmoLoads.conf does not"
					+ " have", place, magazines.m_sAmmoRow), said);
			ComplainIfGroupMagazinesWrong(setup, magazines, place, said);
			if (!named.Contains(magazines.m_sId))
				Warn(place + " is named by no roster or shared list, so nobody gets it", said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectNamedGroups(notnull RK29_KitSetup setup, notnull array<string> outNamed)
	{
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls || !cls.m_aSideMagazines)
				continue;
			foreach (RK29_SideMagazines magazines : cls.m_aSideMagazines)
			{
				if (!magazines)
					continue;
				outNamed.Insert(magazines.m_sGroup);
				CollectChangedGroups(magazines.m_aRoleChanges, outNamed);
			}
		}
		foreach (RK29_MagazineList shared : setup.m_aMagazineLists)
		{
			if (shared && shared.m_aGroups)
				outNamed.InsertAll(shared.m_aGroups);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectChangedGroups(array<ref RK29_RoleMagazines> changes,
		notnull array<string> outNamed)
	{
		if (!changes)
			return;

		foreach (RK29_RoleMagazines change : changes)
		{
			if (change)
				outNamed.Insert(change.m_sGroup);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSharedListsWrong(notnull RK29_KitSetup setup,
		notnull array<string> said)
	{
		array<string> seen = {};
		foreach (RK29_MagazineList shared : setup.m_aMagazineLists)
		{
			if (!shared)
				continue;
			string place = "shared magazine list '" + shared.m_sId + "'";
			ComplainIfBadName(shared.m_sId, place, said);
			if (seen.Contains(shared.m_sId))
				Complain(place + " is written twice", said);
			seen.Insert(shared.m_sId);
			if (setup.FindMagazineGroup(shared.m_sId))
				Complain(place + " has the name of a magazine group, so rosters cannot name that group", said);
			if (!shared.m_aGroups || shared.m_aGroups.IsEmpty())
			{
				Complain(place + " holds no group", said);
				continue;
			}
			foreach (string id : shared.m_aGroups)
			{
				if (!setup.FindMagazineGroup(id))
					Complain(string.Format("%1 names group '%2', which the file does not have", place, id), said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfGroupMagazinesWrong(notnull RK29_KitSetup setup,
		notnull RK29_MagazineGroup magazines, string place, notnull array<string> said)
	{
		if (!magazines.m_aMagazines || magazines.m_aMagazines.IsEmpty())
		{
			Complain(place + " holds no magazine", said);
			return;
		}

		array<string> held = {};
		array<string> offered = {};
		foreach (string id : magazines.m_aMagazines)
		{
			RK29_Magazine magazine = setup.FindMagazine(id);
			if (!magazine)
				Complain(string.Format("%1 names magazine '%2', which the file does not have", place, id), said);
			else if (held.Contains(id))
				Complain(string.Format("%1 names magazine '%2' twice", place, id), said);
			else if (magazine.IsOffered())
				offered.Insert(id);
			held.Insert(id);
		}

		string loaded = magazines.m_sLoaded;
		if (loaded == "" && !offered.IsEmpty())
			loaded = offered[0];
		if (loaded != "" && !offered.Contains(loaded))
			Complain(string.Format("%1 loads '%2', which it does not offer", place, loaded), said);
		if (magazines.m_sExtra != "" && !offered.Contains(magazines.m_sExtra))
			Complain(string.Format("%1 has the extra '%2', which it does not offer", place,
				magazines.m_sExtra), said);
		else if (magazines.m_sExtra != "" && magazines.m_sExtra == loaded)
			Complain(string.Format("%1 has '%2' as both the loaded and the extra one - leave m_sExtra"
				+ " empty", place, loaded), said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfColoursWrong(notnull RK29_Magazine magazine, string where,
		notnull array<string> said)
	{
		if (!magazine.m_aColours)
			return;

		array<string> seen = {};
		foreach (RK29_MagazineColour painted : magazine.m_aColours)
		{
			if (!painted)
				continue;
			if (painted.m_sColour == "" || painted.m_sPrefab == ResourceName.Empty)
				Complain(where + " has a colour without a name or a prefab", said);
			else if (seen.Contains(painted.m_sColour))
				Complain(string.Format("%1 has the colour '%2' twice", where, painted.m_sColour), said);
			seen.Insert(painted.m_sColour);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfAmountsWrong(notnull RK29_KitSetup setup,
		notnull array<string> outLoads, notnull array<string> said)
	{
		array<string> seenRows = {};
		foreach (RK29_AmmoRow row : setup.m_aAmmoRows)
		{
			if (!row)
				continue;
			string place = "ammunition row '" + row.m_sId + "'";
			ComplainIfBadName(row.m_sId, place, said);
			if (seenRows.Contains(row.m_sId))
				Complain(place + " is written twice", said);
			seenRows.Insert(row.m_sId);
			if (setup.FindChoiceGroup(RK29_AmmoRow.GroupIdOf(row.m_sId)))
				Complain(string.Format("%1 makes the list '%2', which a catalog also has", place,
					RK29_AmmoRow.GroupIdOf(row.m_sId)), said);
			if (!row.m_aCells || row.m_aCells.IsEmpty())
			{
				Complain(place + " has no amounts", said);
				continue;
			}

			array<string> seenCells = {};
			foreach (RK29_AmmoCell cell : row.m_aCells)
			{
				if (!cell)
					continue;
				string where = place + " load '" + cell.m_sLoad + "'";
				ComplainIfBadName(cell.m_sLoad, where, said);
				if (seenCells.Contains(cell.m_sLoad))
					Complain(where + " is written twice", said);
				seenCells.Insert(cell.m_sLoad);
				if (!outLoads.Contains(cell.m_sLoad))
					outLoads.Insert(cell.m_sLoad);
				ComplainIfCellWrong(cell, where, said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfCellWrong(notnull RK29_AmmoCell cell, string where,
		notnull array<string> said)
	{
		if (cell.m_iMin < 0 || cell.m_iMax < cell.m_iMin)
			Complain(string.Format("%1 has a max of %2 and a min of %3", where, cell.m_iMax, cell.m_iMin), said);
		if (cell.m_iLoaded < 0 || cell.m_iExtra < 0)
			Complain(where + " starts with less than none", said);
		if (cell.m_iExtra > 0 && cell.m_iLoaded < 1)
			Complain(where + " starts with extra magazines and no loaded one", said);
		if (cell.StartCount() < cell.m_iMin || cell.StartCount() > cell.m_iMax)
			Complain(string.Format("%1 starts with %2, outside its own min %3 and max %4", where,
				cell.StartCount(), cell.m_iMin, cell.m_iMax), said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfGunAmmoWrong(notnull RK29_KitSetup setup,
		notnull array<string> said)
	{
		array<string> colours = {};
		foreach (RK29_Magazine magazine : setup.m_aMagazines)
		{
			if (!magazine || !magazine.m_aColours)
				continue;
			foreach (RK29_MagazineColour painted : magazine.m_aColours)
			{
				if (painted && !colours.Contains(painted.m_sColour))
					colours.Insert(painted.m_sColour);
			}
		}

		foreach (RK29_WeaponDef gun : setup.m_aWeaponDefs)
		{
			if (!gun)
				continue;
			string place = "weapon '" + gun.m_sId + "'";
			if (gun.m_sMagazineColour != "" && !colours.Contains(gun.m_sMagazineColour))
				Complain(string.Format("%1 prefers magazine colour '%2', which no magazine has",
					place, gun.m_sMagazineColour), said);
			if (gun.m_sAmmoRow != "" && !setup.FindAmmoRow(gun.m_sAmmoRow))
				Complain(string.Format("%1 has the ammunition row '%2', which RK29_AmmoLoads.conf"
					+ " does not have", place, gun.m_sAmmoRow), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSideMagazinesWrong(notnull RK29_KitSetup setup,
		notnull array<string> handedOut, notnull array<string> said)
	{
		array<string> sides = {};
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls || !cls.m_aSideMagazines || sides.Contains(cls.m_sSideFactionKey))
				continue;
			sides.Insert(cls.m_sSideFactionKey);

			array<string> everyone = {};
			foreach (RK29_SideMagazines magazines : cls.m_aSideMagazines)
			{
				if (magazines)
					setup.SpreadMagazines(magazines.m_sGroup, everyone);
			}

			string place = string.Format("side '%1' m_aMagazines", cls.m_sSideFactionKey);
			array<string> seen = {};
			foreach (string id : everyone)
			{
				if (!setup.FindMagazineGroup(id))
					Complain(string.Format("%1 names '%2', which is no group or shared list of"
						+ " RK29_Magazines.conf", place, id), said);
				else if (seen.Contains(id))
					Complain(string.Format("%1 has group '%2' more than once, by name or in a shared list",
						place, id), said);
				else if (!setup.SharedListOf(id) && !handedOut.Contains(cls.m_sSideFactionKey + "|" + id))
					Warn(string.Format("%1 names group '%2', which no gun of this side is given", place, id), said);
				seen.Insert(id);
			}

			foreach (RK29_SideMagazines changed : cls.m_aSideMagazines)
			{
				if (changed)
					ComplainIfRoleMagazinesWrong(setup, cls.m_sSideFactionKey, changed,
						string.Format("%1 '%2'", place, changed.m_sGroup), everyone, handedOut, said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfRoleMagazinesWrong(notnull RK29_KitSetup setup, string factionKey,
		notnull RK29_SideMagazines line, string place, notnull array<string> everyone,
		notnull array<string> handedOut, notnull array<string> said)
	{
		if (!line.m_aRoleChanges)
			return;

		foreach (RK29_RoleMagazines change : line.m_aRoleChanges)
		{
			if (!change)
				continue;
			if (change.m_eChange == RK29_EMagazineChange.REPLACE && setup.FindMagazineList(line.m_sGroup))
				Complain(place + " is a shared list, and REPLACE would take all of it away - name the"
					+ " group to replace on a line of its own", said);
			if (change.m_sRole == "" && change.m_sGun == "")
				Complain(string.Format("%1 gives nobody the group '%2' - give it a role or a gun", place,
					change.m_sGroup), said);
			else if (change.m_sRole != "" && !SideHasRole(setup, factionKey, change.m_sRole))
				Complain(string.Format("%1 names role '%2', which no kit of this side has", place,
					change.m_sRole), said);
			else if (change.m_sGun != "" && !setup.FindWeaponDef(change.m_sGun)
				&& !HoldsGunType(setup, change.m_sGun))
				Complain(string.Format("%1 names '%2', which is neither a gun nor a kind of gun", place,
					change.m_sGun), said);
			else if (!setup.FindMagazineGroup(change.m_sGroup))
				Complain(string.Format("%1 gives '%2' the group '%3', which is not in RK29_Magazines.conf",
					place, change.Describe(), change.m_sGroup), said);
			else if (change.m_eChange == RK29_EMagazineChange.APPEND && everyone.Contains(change.m_sGroup))
				Complain(string.Format("%1 gives '%2' the group '%3', which every role of this side has"
					+ " already", place, change.Describe(), change.m_sGroup), said);
			else if (!handedOut.Contains(ChangeKey(factionKey, line, change)))
				Warn(string.Format("%1 gives '%2' the group '%3', and no gun ends up with it - none"
					+ " of them takes it, or other entries name them more closely", place,
					change.Describe(), change.m_sGroup), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static string ChangeKey(string factionKey, notnull RK29_SideMagazines line,
		notnull RK29_RoleMagazines change)
	{
		return factionKey + "|" + line.m_sGroup + "|" + change.Describe() + "|" + change.m_sGroup;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfChangesMixed(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, notnull RK29_WeaponDef gun,
		notnull array<RK29_MagazineGroup> given, notnull array<string> outHandedOut,
		notnull array<string> said)
	{
		foreach (RK29_SideMagazines line : cls.m_aSideMagazines)
		{
			if (!line)
				continue;

			array<RK29_RoleMagazines> deciding = {};
			line.CollectDeciding(setup, RK29_KitTags.RoleOf(cls), gun.m_sId, deciding);
			if (RK29_SideMagazines.HasKind(deciding, RK29_EMagazineChange.REPLACE)
				&& RK29_SideMagazines.HasKind(deciding, RK29_EMagazineChange.APPEND))
				Complain(string.Format("side '%1' m_aMagazines '%2' both replaces and appends for '%3' -"
					+ " make them all REPLACE, or all APPEND to keep '%2'", cls.m_sSideFactionKey,
					line.m_sGroup, deciding[0].Describe()), said);

			foreach (RK29_RoleMagazines change : deciding)
			{
				string handed = ChangeKey(cls.m_sSideFactionKey, line, change);
				if (given.Contains(setup.FindMagazineGroup(change.m_sGroup)) && !outHandedOut.Contains(handed))
					outHandedOut.Insert(handed);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool SideHasRole(notnull RK29_KitSetup setup, string factionKey, string role)
	{
		if (role == "")
			return false;

		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (cls && cls.m_sSideFactionKey == factionKey && RK29_KitTags.RoleOf(cls) == role)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfKitAmmoWrong(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, notnull array<string> loads, notnull array<string> outAskedLoads,
		notnull array<string> outChecked, notnull array<string> outHandedOut, notnull array<string> said)
	{
		RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
		if (!comp)
			return;

		string load = RK29_KitResolve.LoadOf(comp);
		if (!loads.Contains(load))
		{
			Complain(string.Format("kit '%1' has the ammunition load '%2', which no row of"
				+ " RK29_AmmoLoads.conf has", cls.m_sKitName, load), said);
			return;
		}
		outAskedLoads.Insert(load);

		string role = RK29_KitTags.RoleOf(cls);
		RK29_TagsOff withheld = new RK29_TagsOff();
		RK29_KitTags.CollectOffIn(setup, null, cls.m_sSideFactionKey, role, withheld);

		array<ref RK29_ResolvedGroup> own = {};
		CollectOwnGroups(setup, cls, comp, own);
		map<string, int> slotOf = new map<string, int>();
		foreach (int slot, RK29_ResolvedGroup g : own)
		{
			if (!g || !g.IsWeaponGroup())
				continue;
			foreach (RK29_ResolvedEntry e : g.m_aEntries)
			{
				RK29_EntryWeapon entry = RK29_EntryWeapon.Cast(e.m_Def);
				if (!entry)
					continue;
				RK29_WeaponDef gun = setup.FindWeaponDef(entry.m_sWeapon);
				if (!gun)
					continue;

				string key = gun.m_sId + "|" + load + "|" + cls.m_sSideFactionKey + "|" + role;
				if (!outChecked.Contains(key))
				{
					outChecked.Insert(key);
					ComplainIfOfferWrong(setup, cls, gun, load, withheld, outHandedOut, said);
				}
				ComplainIfRowShared(setup, cls, gun, slot, slotOf, said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfRowShared(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, notnull RK29_WeaponDef gun, int slot,
		notnull map<string, int> slotOf, notnull array<string> said)
	{
		array<string> rows = {};
		RK29_AmmoOffer.RowsOf(setup, cls, gun, rows);
		foreach (string row : rows)
		{
			int other;
			if (!slotOf.Find(row, other))
				slotOf.Set(row, slot);
			else if (other != slot)
				Complain(string.Format("kit '%1' has guns with the ammunition row '%2' in two weapon"
					+ " slots - with both picked, only the first gets any", cls.m_sKitName, row), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfOfferWrong(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, notnull RK29_WeaponDef gun, string load,
		notnull RK29_TagsOff withheld, notnull array<string> outHandedOut, notnull array<string> said)
	{
		ResourceName prefab = RK29_KitResolve.WeaponPrefabOfId(setup, gun.m_sId, cls.m_sSideFactionKey);
		if (!RK29_KitCompose.PrefabReadable(prefab))
			return;

		array<RK29_MagazineGroup> given = {};
		RK29_AmmoOffer.GroupsOf(setup, cls, gun, given);
		foreach (RK29_MagazineGroup magazines : given)
		{
			string handed = cls.m_sSideFactionKey + "|" + magazines.m_sId;
			if (!outHandedOut.Contains(handed))
				outHandedOut.Insert(handed);
			ComplainIfSharedOverlaps(setup, cls, gun, magazines, given, said);
		}
		if (cls.m_aSideMagazines)
			ComplainIfChangesMixed(setup, cls, gun, given, outHandedOut, said);

		map<string, string> rowOf = new map<string, string>();
		array<string> rows = {};
		RK29_AmmoOffer.RowsOf(setup, cls, gun, rows);
		foreach (string rowId : rows)
		{
			RK29_AmmoRow row = setup.FindAmmoRow(rowId);
			if (!row)
				continue;

			string place = string.Format("weapon '%1' row '%2' load '%3' side '%4'", gun.m_sId, rowId,
				load, cls.m_sSideFactionKey);
			RK29_AmmoCell cell = row.CellFor(load);
			if (!cell)
			{
				Complain(place + ": the row has amounts for neither that load nor normal", said);
				continue;
			}
			if (cell.m_iMax <= 0)
				continue;
			if (cell.m_iMin < 1 && RK29_ChungusShotgunLoader.Cast(gun.m_Loader))
				Complain(place + ": a kit may carry no shells, and this gun's loader needs one", said);

			RK29_AmmoOffer offer = RK29_AmmoOffer.Make(setup, cls, gun, rowId, load);
			if (!offer)
			{
				Complain(place + ": none of the side's magazine groups fits this gun",
					said);
				continue;
			}
			ComplainIfOfferedRowsWrong(offer, gun, prefab, place, rowOf, said);
			ComplainIfAllWithheld(setup, offer, gun, withheld, place, said);
			ComplainIfStartUneven(offer, place, said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSharedOverlaps(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, notnull RK29_WeaponDef gun, notnull RK29_MagazineGroup magazines,
		notnull array<RK29_MagazineGroup> given, notnull array<string> said)
	{
		RK29_MagazineList shared = setup.SharedListOf(magazines.m_sId);
		if (!shared)
			return;

		array<string> forRoles = {};
		foreach (RK29_SideMagazines line : cls.m_aSideMagazines)
		{
			if (!line)
				continue;
			CollectChangedGroups(line.m_aRoleChanges, forRoles);
		}

		foreach (RK29_MagazineGroup other : given)
		{
			if (other != magazines && !forRoles.Contains(other.m_sId) && other.RowFor(gun) == magazines.RowFor(gun))
				Complain(string.Format("side '%1' weapon '%2' gets group '%3' from shared list '%4' and"
					+ " group '%5' on top - take '%3' out of the shared list and name it in the rosters"
					+ " that want it", cls.m_sSideFactionKey, gun.m_sId, magazines.m_sId, shared.m_sId,
					other.m_sId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfOfferedRowsWrong(notnull RK29_AmmoOffer offer,
		notnull RK29_WeaponDef gun, ResourceName prefab, string place,
		notnull map<string, string> rowOf, notnull array<string> said)
	{
		foreach (RK29_ChoiceEntryBase e : offer.m_Group.m_aEntries)
		{
			RK29_EntryItem magazine = RK29_EntryItem.Cast(e);
			if (!magazine)
				continue;

			string other;
			if (rowOf.Find(magazine.m_sId, other))
				Complain(string.Format("%1: '%2' is also in the gun's row '%3' - the loaded round is"
					+ " known by that name alone", place, magazine.m_sId, other), said);
			else
				rowOf.Set(magazine.m_sId, offer.m_sRow);
			if (magazine.m_iMax < 1)
				Complain(string.Format("%1: '%2' counts for more than the whole allowance", place,
					magazine.m_sId), said);
			if (gun.IsDisposable() || !RK29_KitCompose.PrefabReadable(magazine.m_sPrefab))
				continue;

			RK29_ELoadedSeat seat = RK29_KitCompose.DeriveLoadedSeat(prefab, magazine.m_sPrefab);
			if (seat == RK29_ELoadedSeat.NONE)
				Complain(string.Format("%1: '%2' does not fit the gun, so it does not belong in the group"
					+ " it is in", place, magazine.m_sId), said);
			else if (seat == RK29_ELoadedSeat.UNDERBARREL && offer.m_sRow == gun.m_sAmmoRow)
				Complain(string.Format("%1: '%2' goes in the gun's launcher, so its group needs an"
					+ " m_sAmmoRow of its own", place, magazine.m_sId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfAllWithheld(notnull RK29_KitSetup setup,
		notnull RK29_AmmoOffer offer, notnull RK29_WeaponDef gun, notnull RK29_TagsOff withheld,
		string place, notnull array<string> said)
	{
		foreach (RK29_ChoiceEntryBase e : offer.m_Group.m_aEntries)
		{
			array<string> tags = {};
			RK29_KitTags.TagsOf(setup, null, e, tags);
			if (!withheld.Withholds(setup, tags, gun.m_sId))
				return;
		}
		Complain(place + ": a tag that is off at start keeps every magazine of it away", said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfStartUneven(notnull RK29_AmmoOffer offer, string place,
		notnull array<string> said)
	{
		RK29_EntryItem loaded;
		RK29_EntryItem extra;
		foreach (RK29_ChoiceEntryBase e : offer.m_Group.m_aEntries)
		{
			RK29_EntryItem magazine = RK29_EntryItem.Cast(e);
			if (!magazine)
				continue;
			if (magazine.m_sId == offer.m_sLoaded || (offer.m_sLoaded == "" && !loaded))
				loaded = magazine;
			if (magazine.m_sId == offer.m_sExtra)
				extra = magazine;
		}

		int count = offer.m_Cell.StartCount();
		if (extra && extra != loaded)
		{
			count = offer.m_Cell.m_iLoaded;
			ComplainIfUneven(offer.m_Cell.m_iExtra, extra, place, said);
		}
		if (loaded)
			ComplainIfUneven(count, loaded, place, said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfUneven(int count, notnull RK29_EntryItem magazine, string place,
		notnull array<string> said)
	{
		if (magazine.m_iCost > 1 && count % magazine.m_iCost != 0)
			Complain(string.Format("%1: it starts with %2 of '%3', which counts for %4 each", place, count,
				magazine.m_sId, magazine.m_iCost), said);
	}

	//------------------------------------------------------------------------------------------------
	//! Every faction key an author can write: choice entries in both authoring homes, plus
	//! the alias catalog and per-faction weapon prefabs.
	protected static void VerifyFactionKeys(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> known = {};
		foreach (RK29_ClassSetup c : setup.m_aClasses)
		{
			if (c && c.m_sSideFactionKey != "" && !known.Contains(c.m_sSideFactionKey))
				known.Insert(c.m_sSideFactionKey);
		}
		if (known.IsEmpty())
			return;

		array<string> said = {};
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i];
			if (homes[i] == HOME_CATALOG)
				where = "catalog";
			ComplainIfUnknownFaction(g, known, where, said);
		}

		foreach (RK29_ItemAlias alias : setup.m_aAliases)
		{
			if (!alias || !alias.m_aPerFaction)
				continue;
			array<string> aliasNamed = {};
			foreach (RK29_ItemAliasEntry e : alias.m_aPerFaction)
			{
				if (e)
					ComplainIfFactionKeysWrong(e.m_aFactionKeys, known, aliasNamed,
						"alias '" + alias.m_sAlias + "'", said);
			}
		}

		foreach (RK29_WeaponDef pdef : setup.m_aWeaponDefs)
		{
			if (!pdef || !pdef.m_aPerFaction)
				continue;
			array<string> weaponNamed = {};
			foreach (RK29_WeaponFactionPrefab pf : pdef.m_aPerFaction)
			{
				if (pf)
					ComplainIfFactionKeysWrong(pf.m_aFactionKeys, known, weaponNamed,
						"weapon '" + pdef.m_sId + "' per-faction prefab", said);
			}
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 faction key(s) match no roster or are"
				+ " named twice", said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! One per-faction prefab entry's keys. named collects the keys earlier entries of the same
	//! alias or weapon already took: the resolver returns the first entry naming a faction, so a
	//! later entry naming it again is never read for that faction.
	protected static void ComplainIfFactionKeysWrong(array<string> keys, notnull array<string> known,
		notnull array<string> named, string where, notnull array<string> said)
	{
		if (!keys)
			return;

		foreach (string key : keys)
		{
			if (key == "")
				continue;

			if (!known.Contains(key))
				Complain(string.Format("%1 names faction '%2', which no roster"
					+ " declares - that key can never be reached", where, key), said);
			else if (named.Contains(key))
				Complain(string.Format("%1 names faction '%2' in two entries;"
					+ " the first wins and the second is never read for it", where, key), said);
			named.Insert(key);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One entry id stated twice inside a single group. ResolveGroup keeps the first and drops
	//! the rest, so the twin is absorbed in silence. Usually not a typo: bare-brace arrays in a
	//! child conf merge with the parent's entries, so restating an entry to "override" its count
	//! appends a second copy - what that author wants is an override step's m_aAdjust.
	//! Faction-aware, and it has to be: one id written twice and split by m_aFactionKeys is correct.
	protected static void ComplainIfDuplicateEntries(RK29_ChoiceGroup g, string where,
		notnull array<string> said)
	{
		if (!g || !g.m_aEntries)
			return;

		int n = g.m_aEntries.Count();
		for (int i = 0; i < n; i++)
		{
			RK29_ChoiceEntryBase a = g.m_aEntries[i];
			if (!a || !a.m_bEnabled)
				continue;
			string aid = RK29_KitResolve.EntryIdOf(a);
			if (aid == "")
				continue;

			for (int j = i + 1; j < n; j++)
			{
				RK29_ChoiceEntryBase b = g.m_aEntries[j];
				if (!b || !b.m_bEnabled)
					continue;
				if (RK29_KitResolve.EntryIdOf(b) != aid)
					continue;
				if (!RK29_KitResolve.FactionsOverlap(a, b))
					continue;

				Warn(string.Format("%1 group '%2' states entry '%3'"
					+ " twice; the second is dropped. To change a count or a default, use a"
					+ " override step's m_aAdjust - a bare-brace child array MERGES with the"
					+ " parent's entries, it does not replace them",
					where, g.m_sId, aid), said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Sweeps both authoring homes: a group can live in a catalog or inline on a composition. A
	//! composition's *Ref elements are skipped - the catalog sweep
	//! above already read the definitions they name.
	protected static void VerifyDuplicateEntries(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i];
			if (homes[i] == HOME_CATALOG)
				where = "catalog";
			ComplainIfDuplicateEntries(g, where, said);
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config WARNING - %1 duplicate entry statement(s) were"
				+ " dropped; each is a row an author wrote that the offer never shows",
				said.Count()), LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectSidesReaching(notnull RK29_KitSetup setup,
		notnull map<string, ref array<string>> outSides)
	{
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;

			array<string> reached = {};
			RK29_KitResolve.CollectReachableGroupIds(cls, setup, reached);
			foreach (string groupId : reached)
			{
				array<string> sides = outSides.Get(groupId);
				if (!sides)
				{
					sides = {};
					outSides.Set(groupId, sides);
				}
				if (!sides.Contains(cls.m_sSideFactionKey))
					sides.Insert(cls.m_sSideFactionKey);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Both ways an authored budget leaves a group unusable before anyone has picked anything.
	//!
	//! Over the ceiling: spend is measured with defaults standing in for unpicked rows, so the group
	//! is over budget with no picks at all, DropBlockedPicks then discards every pick of it on each
	//! rebuild, and the stepper's down-step lands back on the default - the player can neither raise
	//! nor lower a row.
	//!
	//! Under the floor: the defaults are what an untouched kit and the Standard preset carry, so a
	//! floor they do not reach refuses every fresh kit at Apply, and the player is told to raise
	//! something in a group they never touched. A floor above the ceiling is the same mistake
	//! stated twice - the runtime clamps it, the authoring is still wrong.
	//!
	//! Per faction, because a list can hold a US and a USSR "he" row and only one
	//! reaches any player. Not covered: an override's m_aAdjust moving a default or a budget per kit.
	protected static void ComplainIfBudgetUnworkable(RK29_ChoiceGroup group, string where,
		array<string> reaching, notnull array<string> said)
	{
		RK29_ItemGroup g = RK29_ItemGroup.Cast(group);
		if (!g || !g.m_bEnabled || g.m_eKind != RK29_EChoiceKind.BUDGETED || !g.m_aEntries)
			return;

		if (g.m_iBudgetMin > g.m_iBudget)
			Complain(string.Format("%1 group '%2' authors a minimum of %3 against"
				+ " a budget of %4; nothing could ever spend that much and the floor is clamped to"
				+ " the budget at runtime", where, g.m_sId, g.m_iBudgetMin, g.m_iBudget), said);

		array<string> keys = {};
		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			if (!e || !e.m_bEnabled || !e.m_aFactionKeys)
				continue;
			foreach (string key : e.m_aFactionKeys)
			{
				if (!keys.Contains(key))
					keys.Insert(key);
			}
		}
		if (keys.IsEmpty())
		{
			keys.Insert("");
		}
		else if (reaching)
		{
			foreach (string reachedSide : reaching)
			{
				if (!keys.Contains(reachedSide))
					keys.Insert(reachedSide);
			}
		}

		foreach (string key : keys)
		{
			int spend = 0;
			foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
			{
				RK29_EntryItem item = RK29_EntryItem.Cast(e);
				if (!item || !item.m_bEnabled)
					continue;
				if (key != "" && item.m_aFactionKeys && !item.m_aFactionKeys.IsEmpty()
					&& !item.m_aFactionKeys.Contains(key))
					continue;
				spend += Math.MaxInt(item.m_iDefault, item.m_iMin) * item.m_iCost;
			}

			string side = key;
			if (side == "")
				side = "every faction";

			if (spend > g.m_iBudget)
			{
				Complain(string.Format("%1 group '%2' authors defaults spending %3"
					+ " against a budget of %4 (%5); the group is over budget before any pick and no"
					+ " row of it can be stepped in either direction",
					where, g.m_sId, spend, g.m_iBudget, side), said);
				continue;
			}

			// against the clamped floor, so a group that already drew the pair complaint above is not
			// measured against a number the runtime will never use
			int floor = Math.MinInt(g.m_iBudgetMin, g.m_iBudget);
			if (floor > 0 && spend < floor)
				Complain(string.Format("%1 group '%2' authors defaults spending %3"
					+ " against a minimum of %4 (%5); an untouched kit of this class would be refused"
					+ " at Apply", where, g.m_sId, spend, floor, side), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfMaxZero(RK29_ChoiceGroup group, string where,
		notnull array<string> said)
	{
		RK29_ItemGroup g = RK29_ItemGroup.Cast(group);
		if (!g || !g.m_bEnabled || g.m_eKind == RK29_EChoiceKind.EXCLUSIVE || !g.m_aEntries)
			return;

		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			RK29_EntryItem item = RK29_EntryItem.Cast(e);
			if (!item || !item.m_bEnabled || item.m_iMax != 0)
				continue;
			Complain(string.Format("%1 group '%2' entry '%3' has a max of 0 - clear"
				+ " its m_bEnabled, or take it out with an override's m_aContents", where, g.m_sId,
				RK29_KitResolve.EntryIdOf(item)), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Same authoring homes as VerifyDuplicateEntries.
	protected static void VerifyBudgets(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		map<string, ref array<string>> sidesOf = new map<string, ref array<string>>();
		CollectSidesReaching(setup, sidesOf);

		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i];
			if (homes[i] == HOME_CATALOG)
				where = "catalog";
			array<string> reaching;
			if (g)
				reaching = sidesOf.Get(g.m_sId);
			ComplainIfBudgetUnworkable(g, where, reaching, said);
			ComplainIfMaxZero(g, where, said);
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 group(s) whose amounts cannot work as"
				+ " authored", said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! A type that is not there packs an item by nothing: no container of its own, and the middling
	//! number for what gives way. Worn rows go to a slot and need none.
	protected static void VerifyItemTypes(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		array<string> seen = {};
		foreach (RK29_ItemType type : setup.m_aItemTypes)
		{
			if (type.m_sId == "" || seen.Contains(type.m_sId))
				Complain(string.Format("item type '%1' has no name, or one another"
					+ " type already uses", type.m_sId), said);
			seen.Insert(type.m_sId);
			if (!type.m_aPreferredContainers || type.m_aPreferredContainers.IsEmpty())
				Complain(string.Format("item type '%1' names no container",
					type.m_sId), said);
		}

		ComplainIfNoSuchType(setup, RK29_KitResolve.STOWED_TYPE, "a stowed attachment", said);

		foreach (RK29_ItemAlias alias : setup.m_aAliases)
		{
			if (alias.m_sType != "")
				ComplainIfNoSuchType(setup, alias.m_sType, "item '" + alias.m_sAlias + "'", said);
		}

		foreach (RK29_WeaponDef def : setup.m_aWeaponDefs)
		{
			string gun = "weapon '" + def.m_sId + "'";
			ComplainIfNoSuchType(setup, def.m_sAmmoType, gun, said);
			if (def.m_sAmmoType == MAGAZINE_TYPE && IsLauncher(def))
				Complain(string.Format("%1 is a launcher, but its m_sAmmoType is"
					+ " still '%2'", gun, MAGAZINE_TYPE), said);
		}

		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i];
			if (homes[i] == HOME_CATALOG)
				where = "catalog";
			ComplainIfRowsUntyped(setup, g, where, said);
		}
	}

	//! RK29_WeaponDef.m_sAmmoType's default.
	protected static const string MAGAZINE_TYPE = "magazines";

	protected static const string HOME_CATALOG = "catalog";
	protected static const int FIT_ONE_KIND = 0;
	protected static const int FIT_GUNS = 1;
	protected static const int FIT_ATTACHMENTS = 2;
	protected static const string HOME_INLINE = "inline";

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfNoSuchType(notnull RK29_KitSetup setup, string typeId, string where,
		notnull array<string> said)
	{
		if (!setup.FindItemType(typeId))
			Complain(string.Format("%1 has the type '%2', which RK29_ItemTypes.conf"
				+ " does not have", where, typeId), said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfRowsUntyped(notnull RK29_KitSetup setup, RK29_ChoiceGroup group,
		string where, notnull array<string> said)
	{
		RK29_ItemGroup g = RK29_ItemGroup.Cast(group);
		if (!g || !g.m_aEntries || RK29_GarmentAttachmentGroup.Cast(g))
			return;

		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			RK29_EntryItem row = RK29_EntryItem.Cast(e);
			RK29_EntryEquipment worn = RK29_EntryEquipment.Cast(e);
			if (!row || (worn && worn.m_sSlot != ""))
				continue;

			string rowWhere = string.Format("%1 group '%2' row '%3'", where, g.m_sId,
				RK29_KitResolve.EntryIdOf(row));
			if (row.m_sPrefab != ResourceName.Empty)
			{
				if (row.m_sType != "")
					ComplainIfNoSuchType(setup, row.m_sType, rowWhere, said);
				else
					Complain(string.Format("%1 names a prefab but no m_sType",
						rowWhere), said);
				continue;
			}

			if (row.m_sType != "")
				Complain(string.Format("%1 sets m_sType, which is only read beside"
					+ " an m_sPrefab", rowWhere), said);

			if (row.m_sAlias != "" && setup.ResolveAliasType(row.m_sAlias) == "")
				Complain(string.Format("%1 carries item '%2', which has no m_sType",
					rowWhere, row.m_sAlias), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsLauncher(notnull RK29_WeaponDef def)
	{
		array<ResourceName> prefabs = {};
		if (def.m_sPrefab != ResourceName.Empty)
			prefabs.Insert(def.m_sPrefab);
		if (def.m_aPerFaction)
		{
			foreach (RK29_WeaponFactionPrefab p : def.m_aPerFaction)
			{
				if (p && p.m_sPrefab != ResourceName.Empty)
					prefabs.Insert(p.m_sPrefab);
			}
		}

		foreach (ResourceName prefab : prefabs)
		{
			Resource res = Resource.Load(prefab);
			if (!res.IsValid())
				continue;
			IEntityComponentSource weapon = SCR_BaseContainerTools.FindComponentSource(res, WeaponComponent);
			EWeaponType kind;
			if (weapon && weapon.Get("WeaponType", kind) && kind == EWeaponType.WT_ROCKETLAUNCHER)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsAmmoList(notnull RK29_KitSetup setup, string groupId)
	{
		foreach (RK29_AmmoRow row : setup.m_aAmmoRows)
		{
			if (row && RK29_AmmoRow.GroupIdOf(row.m_sId) == groupId)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Every adjust target and added group of every override a kit runs has to name a group that
	//! exists: the resolver skips a miss silently at request time, when nobody is reading the
	//! log.
	protected static void VerifyOverrideTargets(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
			if (!comp)
				continue;
			array<RK29_Override> overrides = {};
			RK29_KitResolve.CollectOverrides(cls, comp, setup, overrides);
			foreach (RK29_Override p : overrides)
			{
				if (p.m_aAdjust)
				{
					foreach (RK29_OverrideAdjust adj : p.m_aAdjust)
					{
						if (!adj)
							continue;
						string adjWeapon, adjGroup, adjEntry;
						RK29_KitResolve.SplitTarget(adj.m_sTarget, adjWeapon, adjGroup, adjEntry);
						if (IsAmmoList(setup, adjGroup))
							continue;
						ComplainIfNoSuchGroup(setup, cls, adj.m_sTarget, "adjusts", said);
						if (adj.m_bDefault)
							ComplainIfNoneTargetIsWrong(setup, cls, adj.m_sTarget, "starts on", false, said);
						else
							ComplainIfAdjustTargetsNone(cls, adj.m_sTarget, said);
					}
				}
				if (p.m_aAddGroups)
				{
					foreach (string addId : p.m_aAddGroups)
					{
						if (addId == "" || setup.FindChoiceGroup(addId))
							continue;
						Complain(string.Format("kit '%1' override '%2' adds group"
							+ " '%3', which is in no catalog", cls.m_sKitName, p.m_sId, addId), said);
					}
				}
			}
		}
		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 override target(s) name no group",
				said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifyDefaultKits(notnull RK29_KitSetup setup)
	{
		map<string, string> defaults = new map<string, string>();
		array<string> sideKits = {};
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			sideKits.Insert(cls.m_sSideFactionKey + "|" + cls.m_sKitName);
			if (cls.m_sSideDefaultKit != "" && !defaults.Contains(cls.m_sSideFactionKey))
				defaults.Set(cls.m_sSideFactionKey, cls.m_sSideDefaultKit);
		}

		array<string> said = {};
		foreach (string factionKey, string kitName : defaults)
		{
			if (sideKits.Contains(factionKey + "|" + kitName))
				continue;
			Complain(string.Format("side '%1' default kit '%2' is not a kit on that side - its"
				+ " players start on its first offered kit instead", factionKey, kitName), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A kit's own lines: a list or slot named twice is taken once, and a reference is read for its
	//! m_sRef alone.
	protected static void VerifyKitLines(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
			if (!comp)
				continue;

			if (comp.m_UIInfo && comp.m_UIInfo.GetFactionKey() != "")
				Complain(string.Format("kit '%1' states the side '%2' in its UI info - leave it out, the"
					+ " roster that lists the kit says its side", cls.m_sKitName,
					comp.m_UIInfo.GetFactionKey()), said);

			array<RK29_ChoiceGroup> lists = {};
			array<RK29_ChoiceGroup> lines = {};
			comp.Collect(lines);
			foreach (RK29_ChoiceGroup line : lines)
			{
				string ignored = IgnoredSetting(line);
				if (ignored != "")
					Complain(string.Format("kit '%1' sets %2 on the line that names list '%3' - only the"
						+ " list's name is read there", cls.m_sKitName, ignored, line.RefId()), said);
				lists.Insert(DefinitionOf(setup, line));
			}

			array<RK29_Override> overrides = {};
			RK29_KitResolve.CollectOverrides(cls, comp, setup, overrides);
			foreach (RK29_Override step : overrides)
			{
				if (!step.m_aAddGroups)
					continue;
				foreach (string addId : step.m_aAddGroups)
					lists.Insert(setup.FindChoiceGroup(addId));
			}

			array<string> ids = {};
			foreach (RK29_ChoiceGroup def : lists)
			{
				if (!def || !def.m_bEnabled || def.m_sId == "")
					continue;
				if (ids.Contains(def.m_sId))
				{
					Complain(string.Format("kit '%1' names list '%2' twice - the second is ignored",
						cls.m_sKitName, def.m_sId), said);
					continue;
				}
				ids.Insert(def.m_sId);
			}
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 mistake(s) in the lines naming the kits' lists",
				said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! The first field set on a *Ref line beside its m_sRef, "" for none.
	protected static string IgnoredSetting(notnull RK29_ChoiceGroup line)
	{
		if (line.RefId() == "")
			return "";
		if (line.m_sId != "")
			return "m_sId";
		if (line.m_sDisplayName != "")
			return "m_sDisplayName";
		if (!line.m_bEnabled)
			return "m_bEnabled";
		if (line.m_aEntries && !line.m_aEntries.IsEmpty())
			return "m_aEntries";
		if (line.m_aIncludeGroups && !line.m_aIncludeGroups.IsEmpty())
			return "m_aIncludeGroups";
		if (line.m_aDefaultList && !line.m_aDefaultList.IsEmpty())
			return "m_aDefaultList";
		if (line.m_eSort != RK29_ESort.AS_WRITTEN)
			return "m_eSort";

		RK29_ItemGroup item = RK29_ItemGroup.Cast(line);
		if (!item)
			return "";
		if (item.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
			return "m_eKind";
		if (item.m_iBudget != 0)
			return "m_iBudget";
		if (item.m_iBudgetMin != 0)
			return "m_iBudgetMin";
		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! An adjustment or exclusion may miss on one kit and reach something on the next - a role's
	//! serve every side - so it is an error only where it reaches nothing on any kit that has it.
	protected static void VerifyTargetsReached(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		array<string> hits = {};
		array<string> misses = {};
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
			if (!comp)
				continue;

			array<ref RK29_ResolvedGroup> own = {};
			CollectOwnGroups(setup, cls, comp, own);
			array<RK29_OverrideSubstitute> subs = {};
			RK29_KitResolve.CollectSubstitutions(cls, comp, setup, subs);

			array<RK29_Override> overrides = {};
			RK29_KitResolve.CollectOverrides(cls, comp, setup, overrides);
			foreach (RK29_Override step : overrides)
			{
				if (!step.m_aAdjust)
					continue;
				foreach (RK29_OverrideAdjust adj : step.m_aAdjust)
				{
					if (!adj)
						continue;
					string what = string.Format("override '%1' adjusts '%2'", step.m_sId, adj.m_sTarget);
					if (adj.m_iMax == 0)
						Complain(what + " to a max of 0 - take the row out instead: m_aRemove in"
							+ " m_aContents for a list the kit names, m_aSubstitute to another list"
							+ " for a gun's", said);
					TallyChange(what + NO_KIT_HAS_IT, KitReaches(setup, cls, own, subs, adj.m_sTarget),
						hits, misses);
				}
			}

			if (!comp.m_aExclusions)
				continue;
			foreach (RK29_Exclusion exclusion : comp.m_aExclusions)
			{
				if (!exclusion)
					continue;
				string rule = string.Format("exclusion on '%1' names '", exclusion.m_sWhen);
				TallyChange(rule + exclusion.m_sWhen + "'" + NO_KIT_HAS_IT,
					KitReaches(setup, cls, own, subs, exclusion.m_sWhen), hits, misses);

				array<string> targets = {};
				bool allowOnly = ExclusionTargetsOf(exclusion, targets);
				foreach (string aimed : targets)
					TallyChange(rule + aimed + "'" + NO_KIT_HAS_IT,
						KitReaches(setup, cls, own, subs, aimed), hits, misses);
				if (allowOnly)
					ComplainIfNothingAllowed(cls, exclusion, own, said);
			}
		}

		foreach (string miss : misses)
		{
			if (!hits.Contains(miss))
				Complain(miss, said);
		}
		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 change(s) or rule(s) that do nothing",
				said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! An allow-only rule that leaves one of the kit's lists with no answer at all.
	protected static void ComplainIfNothingAllowed(notnull RK29_ClassSetup cls,
		notnull RK29_Exclusion exclusion, notnull array<ref RK29_ResolvedGroup> own,
		notnull array<string> said)
	{
		foreach (string path : exclusion.m_aAllowOnly)
		{
			string weaponId, groupId, entryId;
			RK29_KitResolve.SplitTarget(path, weaponId, groupId, entryId);
			RK29_ResolvedGroup g = RK29_KitResolve.FindGroupOwnedBy(own, weaponId, groupId);
			if (!g || g.m_bShed || g.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
				continue;

			bool answered = g.m_bAllowEmpty
				&& RK29_KitResolve.AllowedByName(exclusion.m_aAllowOnly, own, g, null);
			foreach (RK29_ResolvedEntry e : g.m_aEntries)
			{
				if (e && RK29_KitResolve.AllowedByName(exclusion.m_aAllowOnly, own, g, e))
					answered = true;
			}
			if (!answered)
				Complain(string.Format("kit '%1' exclusion on '%2' leaves list '%3' with nothing to"
					+ " pick", cls.m_sKitName, exclusion.m_sWhen, g.m_sId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Whether a target names something this kit can offer under some pick: in its own lists, in what
	//! any gun it fields brings, or in what any gear set it holds brings. True where content this
	//! session does not run leaves the answer open.
	protected static bool KitReaches(notnull RK29_KitSetup setup, notnull RK29_ClassSetup cls,
		notnull array<ref RK29_ResolvedGroup> own, notnull array<RK29_OverrideSubstitute> subs,
		string path)
	{
		string weaponId, groupId, entryId;
		RK29_KitResolve.SplitTarget(path, weaponId, groupId, entryId);

		if (weaponId == "")
		{
			RK29_ResolvedGroup g = RK29_KitResolve.FindGroupOwnedBy(own, "", groupId);
			if (g)
				return OwnGroupHolds(g, groupId, entryId);
			if (IsListUnloaded(setup, cls, groupId))
				return true;
		}

		foreach (RK29_ResolvedGroup picks : own)
		{
			if (!picks.IsWeaponGroup() && !picks.IsGearSetGroup())
				continue;
			if (picks.m_bShed)
				return true;
			foreach (RK29_ResolvedEntry e : picks.m_aEntries)
			{
				RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e.m_Def);
				if (gun && RK29_KitResolve.TargetsWeapon(weaponId, gun.m_sWeapon,
					RK29_KitResolve.WeaponVersionOf(setup, gun.m_sWeapon),
					RK29_KitResolve.WeaponTypeOf(setup, gun.m_sWeapon))
					&& GunReaches(setup, cls, subs, gun.m_sWeapon, picks.m_aAttachmentKinds, groupId,
					entryId))
					return true;

				RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e.m_Def);
				if (gearSet && weaponId == "" && GearSetReaches(setup, gearSet, groupId, entryId))
					return true;
			}
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Such a list is never offered, so nothing the kit resolves to tells it from one the kit lacks.
	protected static bool IsListUnloaded(notnull RK29_KitSetup setup, notnull RK29_ClassSetup cls,
		string groupId)
	{
		string factionKey = cls.m_sSideFactionKey;
		RK29_ChoiceGroup def = FindAuthoredGroup(setup, cls, groupId);
		if (!def || !def.m_aEntries || (def.m_aIncludeGroups && !def.m_aIncludeGroups.IsEmpty()))
			return false;

		bool any = false;
		foreach (RK29_ChoiceEntryBase e : def.m_aEntries)
		{
			if (!e || !e.m_bEnabled || RK29_EntryNone.Cast(e)
				|| !RK29_KitResolve.EntryServesFaction(e, factionKey))
				continue;
			if (!RK29_KitResolve.IsEntryUnloaded(e, factionKey, setup))
				return false;
			any = true;
		}
		return any;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool OwnGroupHolds(notnull RK29_ResolvedGroup g, string groupId, string entryId)
	{
		if (entryId == "" || g.m_bShed)
			return true;
		if (entryId == RK29_KitResolve.NONE_ENTRY)
			return g.m_bAllowEmpty;

		RK29_ResolvedEntry e = g.FindEntry(entryId);
		return e && RK29_KitResolve.TargetReaches(g, e, groupId, "");
	}

	//------------------------------------------------------------------------------------------------
	protected static bool GunReaches(notnull RK29_KitSetup setup, notnull RK29_ClassSetup cls,
		notnull array<RK29_OverrideSubstitute> subs, string gunId, array<string> slotKinds,
		string groupId, string entryId)
	{
		RK29_WeaponDef def = setup.FindWeaponDef(gunId);
		if (!def)
			return false;

		string load = RK29_KitResolve.LoadOf(RK29_KitCompose.LoadComposition(cls.m_sComposition));
		array<string> rows = {};
		RK29_AmmoOffer.RowsOf(setup, cls, def, rows);
		foreach (string row : rows)
		{
			if (RK29_AmmoRow.GroupIdOf(row) != groupId)
				continue;
			RK29_AmmoOffer offer = RK29_AmmoOffer.Make(setup, cls, def, row, load);
			if (offer && DefinitionHolds(setup, offer.m_Group, groupId, entryId, cls.m_sSideFactionKey))
				return true;
		}

		array<string> offered = {};
		CollectNamed(slotKinds, offered);
		string gunType = RK29_KitResolve.GunTypeId(def.m_eType);
		foreach (string refId : offered)
		{
			string useId;
			if (!RK29_KitResolve.SubstitutedGroupId(subs, gunId, refId, useId, def.m_sVersionOf,
				gunType))
				continue;
			RK29_ChoiceGroup g = setup.FindChoiceGroup(useId);
			if (g && g.m_bEnabled && DefinitionHolds(setup, g, groupId, entryId, cls.m_sSideFactionKey))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether a list, asked for under its own id or one it includes, holds that entry for that side.
	protected static bool DefinitionHolds(notnull RK29_KitSetup setup, notnull RK29_ChoiceGroup def,
		string groupId, string entryId, string factionKey)
	{
		bool whole = def.m_sId == groupId;
		if (whole)
		{
			if (entryId == "" || HoldsForSide(def, entryId, factionKey))
				return true;
			if (entryId == RK29_KitResolve.NONE_ENTRY)
				return FindNoneEntry(def, factionKey) != null;
		}
		if (!def.m_aIncludeGroups)
			return false;

		foreach (string includeId : def.m_aIncludeGroups)
		{
			if (!whole && includeId != groupId)
				continue;
			RK29_ChoiceGroup inc = setup.FindChoiceGroup(includeId);
			if (inc && inc.m_bEnabled && (entryId == "" || HoldsForSide(inc, entryId, factionKey)))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HoldsForSide(notnull RK29_ChoiceGroup def, string entryId, string factionKey)
	{
		if (!def.m_aEntries)
			return false;

		foreach (RK29_ChoiceEntryBase e : def.m_aEntries)
		{
			if (e && e.m_bEnabled && !RK29_EntryNone.Cast(e)
				&& RK29_KitResolve.EntryIdOf(e) == entryId
				&& RK29_KitResolve.EntryServesFaction(e, factionKey))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool GearSetReaches(notnull RK29_KitSetup setup,
		notnull RK29_EntryGearSet gearSet, string groupId, string entryId)
	{
		array<string> ids = {};
		RK29_KitResolve.GearSetGroupIdsOf(gearSet, ids);
		if (!ids.Contains(groupId))
			return false;
		if (entryId == "")
			return true;
		if (groupId != RK29_KitResolve.GearSetVariantIdOf(gearSet.m_sId))
			return SetGroupHasRow(setup, gearSet, groupId, entryId, true);
		if (!gearSet.m_aVariants)
			return false;

		foreach (RK29_GearSetVariant v : gearSet.m_aVariants)
		{
			if (v && v.m_sId == entryId)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! What the overrides' m_aContents put into lists, whichever side each entry is for.
	protected static void CollectAddedEntries(notnull RK29_KitSetup setup,
		notnull array<RK29_Override> overrides, notnull array<RK29_ChoiceEntryBase> outEntries)
	{
		foreach (RK29_Override step : overrides)
		{
			if (!step.m_aContents)
				continue;

			foreach (RK29_OverrideContents change : step.m_aContents)
			{
				if (!change || !change.m_aAdd)
					continue;

				foreach (string what : change.m_aAdd)
				{
					string weaponId, listId, entryId;
					RK29_KitResolve.SplitTarget(what, weaponId, listId, entryId);
					RK29_ChoiceGroup from = setup.FindChoiceGroup(listId);
					if (!from || !from.m_aEntries)
						continue;

					foreach (RK29_ChoiceEntryBase e : from.m_aEntries)
					{
						if (e && (entryId == "" || RK29_KitResolve.EntryIdOf(e) == entryId))
							outEntries.Insert(e);
					}
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectOwnGroups(notnull RK29_KitSetup setup, notnull RK29_ClassSetup cls,
		notnull RK29_KitComposition comp, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		array<RK29_Override> overrides = {};
		RK29_KitResolve.CollectOverrides(cls, comp, setup, overrides);
		array<RK29_OverrideSubstitute> subs = {};
		RK29_KitResolve.CollectSubstitutions(cls, comp, setup, subs);
		RK29_TagsOff withheld = new RK29_TagsOff();
		RK29_KitResolve.CollectKitOwnGroups(cls, comp, overrides, subs, setup, withheld, outGroups);
		RK29_KitResolve.ApplyContents(overrides, setup, withheld, cls.m_sSideFactionKey, outGroups);
	}

	//------------------------------------------------------------------------------------------------
	//! The kit's own list of that id once its overrides changed what the lists hold, null for a
	//! list a gun or a gear set brings.
	protected static RK29_ResolvedGroup FindOwnGroup(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, string weaponId, string groupId)
	{
		RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
		if (!comp)
			return null;

		array<ref RK29_ResolvedGroup> groups = {};
		CollectOwnGroups(setup, cls, comp, groups);
		RK29_ResolvedGroup found = RK29_KitResolve.FindGroupOwnedBy(groups, weaponId, groupId);
		return found;
	}

	//------------------------------------------------------------------------------------------------
	//! Runs every kit's m_aContents as BuildOffer does and names what had no effect. A change may
	//! miss on one kit and hit on the next - one override serves every side - so it is an error only
	//! where it never hits.
	protected static void VerifyContents(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		array<string> warned = {};
		array<string> hits = {};
		array<string> misses = {};
		RK29_TagsOff withheld = new RK29_TagsOff();
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
			if (!comp)
				continue;

			array<RK29_Override> overrides = {};
			RK29_KitResolve.CollectOverrides(cls, comp, setup, overrides);
			array<RK29_OverrideSubstitute> subs = {};
			RK29_KitResolve.CollectSubstitutions(cls, comp, setup, subs);
			array<ref RK29_ResolvedGroup> groups = {};
			RK29_KitResolve.CollectKitOwnGroups(cls, comp, overrides, subs, setup, withheld, groups);

			foreach (RK29_Override step : overrides)
			{
				if (!step.m_aContents)
					continue;

				foreach (RK29_OverrideContents change : step.m_aContents)
				{
					if (!change || ComplainIfContentsMalformed(change, step.m_sId, said))
						continue;

					RK29_ContentsResult result = RK29_KitResolve.ApplyContentsChange(change, setup,
						withheld, cls.m_sSideFactionKey, groups);
					ComplainIfCannotAdd(cls, change, step.m_sId, result, said);
					TallyAdds(change, step.m_sId, result, hits, misses);
					TallyRemovals(change, step.m_sId, result, hits, misses);
					TallyStarts(change, step.m_sId, result, hits, misses, said);
				}
			}

			ComplainIfStartAdjusted(overrides, groups, said);
			foreach (RK29_ResolvedGroup own : groups)
				WarnIfStartless(cls, own, warned);
			ComplainIfWornListEmpty(cls, groups, said);
			ComplainIfWornListTaggedAway(setup, cls, comp, overrides, subs, groups, said);
		}

		foreach (string miss : misses)
		{
			if (!hits.Contains(miss))
				Complain(miss, said);
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 mistake(s) in what the kits' lists hold",
				said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	static void VerifyWornStarts(string kitName, notnull array<ref RK29_ResolvedGroup> offer)
	{
		array<string> said = {};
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
			if (!e || !e.m_bBlocked || e.m_iBlockedOver >= 0 || e.m_sBlockedGroup == "")
				continue;

			string why = "leaves no room for '" + e.m_sBlockedGroup + "', which it must wear";
			if (e.m_sBlockedEntry != "")
				why = "cannot be worn with '" + e.m_sBlockedEntry + "' in '" + e.m_sBlockedGroup + "'";
			Complain("kit '" + kitName + "' starts on '" + start + "' in '" + g.m_sId + "', which "
				+ why, said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void Complain(string what, notnull array<string> said)
	{
		if (said.Contains(what))
			return;
		said.Insert(what);
		Print("[RK29] config ERROR - " + what, LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static void Warn(string what, notnull array<string> said)
	{
		if (said.Contains(what))
			return;
		said.Insert(what);
		Print("[RK29] config WARNING - " + what, LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	protected static string ContentsWhere(notnull RK29_OverrideContents change)
	{
		if (change.m_sSlot != "")
			return "the " + change.m_sSlot + " slot's list";
		return "list '" + change.m_sGroup + "'";
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ComplainIfContentsMalformed(notnull RK29_OverrideContents change,
		string stepId, notnull array<string> said)
	{
		string place = string.Format("override '%1' changes %2", stepId, ContentsWhere(change));
		if (stepId == "")
			Complain(place + ": give it a name that says why", said);
		if ((change.m_sSlot == "") == (change.m_sGroup == ""))
		{
			Complain(place + ": state a slot or a list, one of the two", said);
			return true;
		}

		bool removes = change.m_aRemove && !change.m_aRemove.IsEmpty();
		bool adds = change.m_aAdd && !change.m_aAdd.IsEmpty();
		bool starts = change.m_aDefaultList && !change.m_aDefaultList.IsEmpty();
		if (!removes && !adds && !starts)
		{
			Complain(place + " but adds nothing, removes nothing and names no start", said);
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfCannotAdd(notnull RK29_ClassSetup cls,
		notnull RK29_OverrideContents change, string stepId, notnull RK29_ContentsResult result,
		notnull array<string> said)
	{
		if (!change.m_aAdd || change.m_aAdd.IsEmpty())
			return;

		string place = string.Format("kit '%1' override '%2' adds to %3", cls.m_sKitName, stepId,
			ContentsWhere(change));
		if (!result.m_Group)
		{
			Complain(place + ", but the kit has no such list of its own", said);
			return;
		}
		foreach (string fault : result.m_aFaults)
			Complain(place + ": " + fault, said);
	}

	//------------------------------------------------------------------------------------------------
	//! Silent where ComplainIfCannotAdd has already spoken.
	protected static void TallyAdds(notnull RK29_OverrideContents change, string stepId,
		notnull RK29_ContentsResult result, notnull array<string> hits, notnull array<string> misses)
	{
		if (!change.m_aAdd || change.m_aAdd.IsEmpty() || !result.m_Group)
			return;

		string what = string.Format("override '%1' adds '%2' to %3, but on every kit using it that is"
			+ " for another side or switched off", stepId, SCR_StringHelper.Join("', '", change.m_aAdd),
			ContentsWhere(change));
		bool hit = result.m_iAdded > 0 || result.m_bShed || !result.m_aFaults.IsEmpty();
		TallyChange(what, hit, hits, misses);
	}

	protected static const string NO_KIT_HAS_IT = ", which no kit using it has there";

	//------------------------------------------------------------------------------------------------
	protected static void TallyRemovals(notnull RK29_OverrideContents change, string stepId,
		notnull RK29_ContentsResult result, notnull array<string> hits, notnull array<string> misses)
	{
		string place = string.Format("override '%1'", stepId);
		if (!change.m_aRemove)
			return;

		foreach (string goneId : change.m_aRemove)
		{
			bool hit = result.m_Group
				&& (result.m_Group.m_bShed || !result.m_aNotFound.Contains(goneId));
			TallyChange(place + " removes '" + goneId + "' from " + ContentsWhere(change)
				+ NO_KIT_HAS_IT, hit, hits, misses);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void TallyChange(string what, bool hit, notnull array<string> hits,
		notnull array<string> misses)
	{
		if (hit)
			hits.Insert(what);
		else if (!misses.Contains(what))
			misses.Insert(what);
	}

	//------------------------------------------------------------------------------------------------
	//! A shared override may name one start per side, so a name is wrong only where no kit using it
	//! has that entry.
	protected static void TallyStarts(notnull RK29_OverrideContents change, string stepId,
		notnull RK29_ContentsResult result, notnull array<string> hits, notnull array<string> misses,
		notnull array<string> said)
	{
		if (!change.m_aDefaultList)
			return;

		RK29_ResolvedGroup g = result.m_Group;
		string place = string.Format("override '%1' starts %2", stepId, ContentsWhere(change));
		foreach (string startId : change.m_aDefaultList)
		{
			if (g && g.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
				Complain(place + " on '" + startId + "', but that is a list of amounts", said);

			bool hit = g && (g.m_bShed || g.FindEntry(startId) != null);
			if (g && startId == RK29_KitResolve.NONE_ENTRY)
				hit = g.m_bAllowEmpty;
			TallyChange(place + " on '" + startId + "'" + NO_KIT_HAS_IT, hit, hits, misses);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfStartAdjusted(notnull array<RK29_Override> overrides,
		notnull array<ref RK29_ResolvedGroup> groups, notnull array<string> said)
	{
		foreach (RK29_Override step : overrides)
		{
			if (!step.m_aAdjust)
				continue;

			foreach (RK29_OverrideAdjust adj : step.m_aAdjust)
			{
				if (!adj || !adj.m_bDefault)
					continue;

				string weaponId, groupId, entryId;
				RK29_KitResolve.SplitTarget(adj.m_sTarget, weaponId, groupId, entryId);
				if (RK29_KitResolve.FindGroupOwnedBy(groups, weaponId, groupId))
					Complain(string.Format("override '%1' sets m_bDefault on '%2', one of the kit's own"
						+ " lists - name it in m_aDefaultList under m_aContents instead", step.m_sId,
						adj.m_sTarget), said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnIfStartless(notnull RK29_ClassSetup cls, notnull RK29_ResolvedGroup g,
		notnull array<string> said)
	{
		if (g.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
			return;

		string named = g.NamedStart();
		if (named != "" && named != g.m_sUnnamedStart)
			return;

		int answers = g.m_aEntries.Count();
		if (g.m_bAllowEmpty)
			answers++;
		if (answers < 2)
			return;

		string startId = RK29_KitResolve.NONE_ENTRY;
		RK29_ResolvedEntry start = g.DefaultEntry();
		if (start)
			startId = start.m_sId;
		Warn(string.Format("kit '%1' has nothing that list '%2' names in"
			+ " m_aDefaultList and this session loads, so it starts on '%3'", cls.m_sKitName, g.m_sId, startId),
			said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfWornListEmpty(notnull RK29_ClassSetup cls,
		notnull array<ref RK29_ResolvedGroup> groups, notnull array<string> said)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || g.m_sWornSlot == "" || g.m_bAllowEmpty || g.m_bShed)
				continue;
			if (!AnyoneCanWear(g))
				Complain(string.Format("kit '%1' must wear something from list '%2', but it"
					+ " is empty or donor only for this side", cls.m_sKitName, g.m_sId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool AnyoneCanWear(notnull RK29_ResolvedGroup g)
	{
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (e && e.m_Def && !e.m_Def.m_bDonorOnly)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfWornListTaggedAway(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, notnull RK29_KitComposition comp,
		notnull array<RK29_Override> overrides, notnull array<RK29_OverrideSubstitute> subs,
		notnull array<ref RK29_ResolvedGroup> groups, notnull array<string> said)
	{
		RK29_TagsOff off = new RK29_TagsOff();
		RK29_KitTags.CollectOff(setup, cls.m_sSideFactionKey, RK29_KitTags.RoleOf(cls), off);
		if (off.IsEmpty())
			return;

		array<ref RK29_ResolvedGroup> tagged = {};
		RK29_KitResolve.CollectKitOwnGroups(cls, comp, overrides, subs, setup, off, tagged);
		RK29_KitResolve.ApplyContents(overrides, setup, off, cls.m_sSideFactionKey, tagged);
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || g.m_sWornSlot == "" || g.m_bAllowEmpty || !AnyoneCanWear(g))
				continue;
			RK29_ResolvedGroup after = RK29_KitResolve.FindGroupOwnedBy(tagged, "", g.m_sId);
			if (!after || !AnyoneCanWear(after))
				Complain(string.Format("kit '%1' must wear something from list '%2', but"
					+ " everything it holds for this side is behind a tag that is off at start",
					cls.m_sKitName, g.m_sId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A substitution that names nothing is the dangerous config error here, and silent by
	//! construction: a step meant to restrict a kit that reaches no group simply does not run,
	//! and the kit looks exactly like the stock one. So every substitution is measured at boot against
	//! the group references its kit can ever make - the composition's catalog ids and inline
	//! groups, plus the attachment lists of the slot offering each resolvable weapon, which is exactly what BuildOffer substitutes at. ERROR: no
	//! target, a target naming an entry, or m_sReplaceWith naming a group no catalog holds.
	//! WARNING: a target reaching nothing; two substitutions reaching one reference (the later
	//! wins) from one file, where a later file in the inheritance chain refining an earlier one's
	//! is meant; a side's substitution that one of the kit's own outranks. An empty
	//! m_sReplaceWith is the removal form.
	protected static void VerifySubstitutions(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		array<string> warned = {};

		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
			if (!comp)
				continue;

			// the order the resolver reads them in, and therefore what "later wins" is measured
			// against - mirrors RK29_KitResolve.CollectSubstitutions, which is authored order
			array<RK29_Override> overrides = {};
			RK29_KitResolve.CollectSteps(comp.m_aOverrides, setup, overrides);
			bool substitutes = false;
			foreach (RK29_Override step : overrides)
			{
				if (step.m_aSubstitute && !step.m_aSubstitute.IsEmpty())
					substitutes = true;
			}
			if (!substitutes)
				continue;

			array<string> refs = {};
			CollectGroupRefs(setup, cls, comp, refs);
			array<int> depths = {};
			StepDepths(setup, cls.m_sComposition, overrides, depths);
			map<string, RK29_Override> sideClaims = new map<string, RK29_Override>();
			CollectSideClaims(setup, cls, comp, overrides.Count(), refs, sideClaims);

			string place = "kit '" + cls.m_sKitName + "'";
			// references an earlier substitution already took, so the second can say it replaces one
			map<string, int> claimed = new map<string, int>();
			foreach (int i, RK29_Override step : overrides)
			{
				if (!step.m_aSubstitute)
					continue;
				foreach (RK29_OverrideSubstitute sub : step.m_aSubstitute)
				{
					if (!sub)
						continue;
					array<string> reached = {};
					ComplainIfSubstitutionMisses(setup, place, sub, refs, reached, warned, said);
					foreach (string offered : reached)
					{
						WarnIfSideOutranked(place, sideClaims, offered, step, warned);
						int earlier;
						bool taken = claimed.Find(offered, earlier);
						if (taken && depths[i] >= depths[earlier])
							WarnSubstitutedTwice(place, offered, sub, warned);
						claimed.Set(offered, i);
					}
				}
			}
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 override substitution(s) cannot run as"
				+ " authored. A substitution names a whole GROUP - \"group\" or \"weapon:group\""
				+ " - and replaces it with another catalog group, or with nothing at all",
				said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifySideSubstitutions(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		array<string> warned = {};
		array<string> sides = {};
		foreach (RK29_ClassSetup first : setup.m_aClasses)
		{
			if (!first || !first.m_aSideOverrides || sides.Contains(first.m_sSideFactionKey))
				continue;
			sides.Insert(first.m_sSideFactionKey);

			array<string> refs = {};
			foreach (RK29_ClassSetup cls : setup.m_aClasses)
			{
				if (!cls || cls.m_sSideFactionKey != first.m_sSideFactionKey)
					continue;
				RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
				if (comp)
					CollectGroupRefs(setup, cls, comp, refs);
			}

			array<RK29_Override> overrides = {};
			RK29_KitResolve.CollectSteps(first.m_aSideOverrides, setup, overrides);
			string place = "side '" + first.m_sSideFactionKey + "'";
			array<string> claimed = {};
			foreach (RK29_Override step : overrides)
			{
				if (!step.m_aSubstitute)
					continue;
				foreach (RK29_OverrideSubstitute sub : step.m_aSubstitute)
				{
					if (!sub)
						continue;
					array<string> reached = {};
					ComplainIfSubstitutionMisses(setup, place, sub, refs, reached, warned, said);
					foreach (string offered : reached)
					{
						if (claimed.Contains(offered))
							WarnSubstitutedTwice(place, offered, sub, warned);
						else
							claimed.Insert(offered);
					}
				}
			}
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 side substitution(s) cannot run as"
				+ " authored", said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! A role's opt-out holds on every side, so a side without that rule is normal there.
	protected static void VerifySideOptOuts(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		array<string> anySide = {};
		foreach (RK29_ClassSetup any : setup.m_aClasses)
		{
			if (any)
				CollectSideRuleIds(setup, any, anySide);
		}

		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
			if (!comp || !comp.m_aSideOptOuts)
				continue;

			array<string> ownSide = {};
			CollectSideRuleIds(setup, cls, ownSide);
			array<string> fromRole = {};
			bool roleKnown = CollectRoleOptOuts(cls.m_sComposition, fromRole);

			foreach (string optOut : comp.m_aSideOptOuts)
			{
				if (!anySide.Contains(optOut))
					Complain(string.Format("kit '%1' opts out of '%2', which no side's roster states"
						+ " - nothing is switched off", cls.m_sKitName, optOut), said);
				else if (roleKnown && !fromRole.Contains(optOut) && !ownSide.Contains(optOut))
					Complain(string.Format("kit '%1' opts out of '%2', which its own side does not"
						+ " state - nothing is switched off", cls.m_sKitName, optOut), said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectSideRuleIds(notnull RK29_KitSetup setup,
		notnull RK29_ClassSetup cls, notnull array<string> outIds)
	{
		array<RK29_Override> side = {};
		RK29_KitResolve.CollectSteps(cls.m_aSideOverrides, setup, side);
		foreach (RK29_Override step : side)
		{
			if (step.m_sId != "" && !outIds.Contains(step.m_sId))
				outIds.Insert(step.m_sId);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Read off the parent conf, since the loaded composition has the two merged. False where the
	//! conf has no parent to read.
	protected static bool CollectRoleOptOuts(ResourceName composition, notnull array<string> outOptOuts)
	{
		Resource res = Resource.Load(composition);
		if (!res.IsValid())
			return false;

		BaseContainer role = res.GetResource().ToBaseContainer().GetAncestor();
		if (!role)
			return false;

		role.Get("m_aSideOptOuts", outOptOuts);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static void LoadAncestors(ResourceName composition,
		notnull array<ref RK29_KitComposition> outComps, notnull array<ResourceName> outFiles)
	{
		Resource res = Resource.Load(composition);
		if (!res.IsValid())
			return;

		BaseContainer up = res.GetResource().ToBaseContainer().GetAncestor();
		while (up)
		{
			RK29_KitComposition comp = RK29_KitComposition.Cast(
				BaseContainerTools.CreateInstanceFromContainer(up));
			if (!comp)
				return;
			outComps.Insert(comp);
			outFiles.Insert(up.GetResourceName());
			up = up.GetAncestor();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void StepDepths(notnull RK29_KitSetup setup, ResourceName composition,
		notnull array<RK29_Override> steps, notnull array<int> outDepths)
	{
		for (int i = 0, n = steps.Count(); i < n; i++)
		{
			outDepths.Insert(0);
		}

		array<ref RK29_KitComposition> ancestors = {};
		array<ResourceName> files = {};
		LoadAncestors(composition, ancestors, files);
		foreach (int depth, RK29_KitComposition ancestor : ancestors)
		{
			array<RK29_Override> inherited = {};
			RK29_KitResolve.CollectSteps(ancestor.m_aOverrides, setup, inherited);
			foreach (int k, RK29_Override step : steps)
			{
				if (HoldsStep(inherited, step))
					outDepths[k] = depth + 1;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HoldsStep(notnull array<RK29_Override> steps, notnull RK29_Override step)
	{
		if (steps.Contains(step))
			return true;
		if (step.m_sId == "")
			return false;

		foreach (RK29_Override other : steps)
		{
			if (other.m_sId == step.m_sId)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectSideClaims(notnull RK29_KitSetup setup, notnull RK29_ClassSetup cls,
		notnull RK29_KitComposition comp, int ownSteps, notnull array<string> refs,
		notnull map<string, RK29_Override> outClaims)
	{
		array<RK29_Override> all = {};
		RK29_KitResolve.CollectOverrides(cls, comp, setup, all);
		int sideSteps = all.Count() - ownSteps;
		for (int i = 0; i < sideSteps; i++)
		{
			RK29_Override step = all[i];
			if (!step.m_aSubstitute)
				continue;
			foreach (RK29_OverrideSubstitute sub : step.m_aSubstitute)
			{
				if (!sub)
					continue;
				array<string> reached = {};
				SubstitutionReaches(setup, sub, refs, reached);
				foreach (string offered : reached)
				{
					outClaims.Set(offered, step);
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnIfSideOutranked(string place,
		notnull map<string, RK29_Override> sideClaims, string offered,
		notnull RK29_Override kitStep, notnull array<string> warned)
	{
		RK29_Override sideStep = sideClaims.Get(offered);
		if (!sideStep)
			return;

		Warn(string.Format("%1 substitutes '%2' in its side's override '%3' and again in its own"
			+ " override '%4' - the side's is read first and always loses, so it never runs on this"
			+ " kit; drop one of the two, or leave '%3' off this kit with m_aSideOptOuts",
			place, offered, sideStep.m_sId, kitStep.m_sId), warned);
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnSubstitutedTwice(string place, string offered,
		notnull RK29_OverrideSubstitute later, notnull array<string> warned)
	{
		Warn(string.Format("%1 substitutes '%2' twice -"
			+ " '%3' is the later step and wins",
			place, offered, later.m_sTarget), warned);
	}

	//------------------------------------------------------------------------------------------------
	protected static void SubstitutionReaches(notnull RK29_KitSetup setup,
		notnull RK29_OverrideSubstitute sub, notnull array<string> refs,
		notnull array<string> outReached)
	{
		string subWeapon, subGroup, subEntry;
		RK29_KitResolve.SplitTarget(sub.m_sTarget, subWeapon, subGroup, subEntry);
		if (sub.m_sTarget == "" || subEntry != "")
			return;

		foreach (string offered : refs)
		{
			string refWeapon, refGroup, refEntry;
			RK29_KitResolve.SplitTarget(offered, refWeapon, refGroup, refEntry);
			if (refGroup != subGroup)
				continue;
			// an empty weapon axis matches any owner - the reading targets had before the axis
			// existed
			if (!RK29_KitResolve.TargetsWeapon(subWeapon, refWeapon,
				RK29_KitResolve.WeaponVersionOf(setup, refWeapon),
				RK29_KitResolve.WeaponTypeOf(setup, refWeapon)))
				continue;
			outReached.Insert(offered);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnIfGunAxisAmbiguous(notnull RK29_KitSetup setup, string place,
		string path, notnull array<string> warned)
	{
		string weaponId, groupId, entryId;
		RK29_KitResolve.SplitTarget(path, weaponId, groupId, entryId);
		if (weaponId == "" || !setup.FindWeaponDef(weaponId) || !IsGunTypeId(weaponId))
			return;

		Warn(string.Format("%1 '%2' names '%3', which is both a gun and a gun type - it matches"
			+ " that gun AND every gun of type %3; give the gun another id if only it is meant",
			place, path, weaponId), warned);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HoldsGunType(notnull RK29_KitSetup setup, string tag)
	{
		array<string> reached = {};
		RK29_KitTags.Expand(setup, tag, reached);
		foreach (string id : reached)
		{
			if (IsGunTypeId(id))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsGunTypeId(string id)
	{
		array<int> values = {};
		SCR_Enum.GetEnumValues(RK29_EGunType, values);
		foreach (int value : values)
		{
			if (value != RK29_EGunType.NONE && RK29_KitResolve.GunTypeId(value) == id)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! What can never run goes to `said`, warnings to `warned`, which is not counted: one that
	//! reaches nothing is authored wrongly but is not malformed.
	protected static void ComplainIfSubstitutionMisses(notnull RK29_KitSetup setup, string place,
		notnull RK29_OverrideSubstitute sub,
		notnull array<string> refs, notnull array<string> outReached,
		notnull array<string> warned, notnull array<string> said)
	{
		if (sub.m_sTarget == "")
		{
			Complain(string.Format("%1 states a substitution with no"
				+ " target - it addresses nothing", place), said);
			return;
		}

		// Empty is the removal form, and is how "this weapon takes irons" is authored
		if (sub.m_sReplaceWith != "" && !setup.FindChoiceGroup(sub.m_sReplaceWith))
			Complain(string.Format("%1 substitutes '%2' with '%3',"
				+ " which is not in any catalog",
				place, sub.m_sTarget, sub.m_sReplaceWith), said);

		string subWeapon, subGroup, subEntry;
		RK29_KitResolve.SplitTarget(sub.m_sTarget, subWeapon, subGroup, subEntry);
		if (subEntry != "")
		{
			Complain(string.Format("%1 substitutes '%2', which names"
				+ " an ENTRY - a substitution swaps whole groups, so this substitution will never run",
				place, sub.m_sTarget), said);
			return;
		}

		WarnIfGunAxisAmbiguous(setup, place + " substitution", sub.m_sTarget, warned);
		int before = outReached.Count();
		SubstitutionReaches(setup, sub, refs, outReached);
		if (outReached.Count() == before)
			Warn(string.Format("%1 substitutes '%2', which"
				+ " matches no group offered there - the step does NOTHING, and a step meant to"
				+ " restrict a kit that does nothing hands the player more than the author"
				+ " intended", place, sub.m_sTarget), warned);
	}

	//------------------------------------------------------------------------------------------------
	//! Every group reference a kit can make, spelled the way an override target spells it: "group"
	//! for a kit-level one, "weapon:group" for one a gun brings - the attachment lists of the slot
	//! offering it. Not chased: a weapon slot a substitution itself
	//! replaces.
	protected static void CollectGroupRefs(notnull RK29_KitSetup setup, notnull RK29_ClassSetup cls,
		notnull RK29_KitComposition comp, notnull array<string> outRefs)
	{
		array<string> weaponIds = {};
		map<string, ref array<string>> kindsByGun = new map<string, ref array<string>>();

		array<RK29_ChoiceGroup> stated = {};
		comp.Collect(stated);
		foreach (RK29_ChoiceGroup g : stated)
		{
			if (!g)
				continue;

			string refId = g.RefId();
			if (refId != "")
			{
				if (!outRefs.Contains(refId))
					outRefs.Insert(refId);
				continue;
			}

			if (g.m_sId == "")
				continue;
			if (!outRefs.Contains(g.m_sId))
				outRefs.Insert(g.m_sId);

			RK29_SlotGuns slot = RK29_SlotGuns.Cast(g);
			if (!slot)
				continue;
			array<string> gunIds = {};
			CollectWeaponIds(slot, gunIds);
			foreach (string gunId : gunIds)
			{
				if (!weaponIds.Contains(gunId))
					weaponIds.Insert(gunId);
				AddKinds(gunId, slot.m_aAttachments, kindsByGun);
			}
		}

		array<RK29_Override> overrides = {};
		RK29_KitResolve.CollectOverrides(cls, comp, setup, overrides);
		foreach (RK29_Override step : overrides)
		{
			if (!step.m_aAddGroups)
				continue;
			foreach (string addId : step.m_aAddGroups)
			{
				if (!outRefs.Contains(addId))
					outRefs.Insert(addId);
			}
		}

		foreach (string wid : weaponIds)
		{
			RK29_WeaponDef wdef = setup.FindWeaponDef(wid);
			if (!wdef)
				continue;

			array<string> named = {};
			CollectNamed(kindsByGun.Get(wid), named);
			foreach (string gid : named)
			{
				AppendGroupRef(outRefs, wid, gid);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void AppendGroupRef(notnull array<string> outRefs, string weaponId, string groupId)
	{
		string path = weaponId + ":" + groupId;
		if (!outRefs.Contains(path))
			outRefs.Insert(path);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectWeaponIds(notnull RK29_ChoiceGroup g, notnull array<string> outIds)
	{
		if (!g.m_aEntries)
			return;

		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			RK29_EntryWeapon w = RK29_EntryWeapon.Cast(e);
			if (!w || w.m_sWeapon == "")
				continue;
			if (!outIds.Contains(w.m_sWeapon))
				outIds.Insert(w.m_sWeapon);
		}
	}
}
