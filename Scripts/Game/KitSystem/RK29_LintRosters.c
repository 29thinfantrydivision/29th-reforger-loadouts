//------------------------------------------------------------------------------------------------
//! Checks on what a side's roster names: guns, slots, kit files and default kits.
//------------------------------------------------------------------------------------------------
class RK29_LintRosters
{
	//------------------------------------------------------------------------------------------------
	static void VerifySideGear(notnull RK29_KitSetup setup)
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

		foreach (RK29_SideKit sideKit : setup.m_aKits)
		{
			if (!sideKit || sides.Contains(sideKit.m_sSideFactionKey))
				continue;
			sides.Insert(sideKit.m_sSideFactionKey);
			array<string> none = {};
			heldBySide.Set(sideKit.m_sSideFactionKey, none);
			ComplainIfSideGunsWrong(setup, sideKit, gunTypes, said);
			RK29_LintClothes.ComplainIfSideClothesWrong(setup, sideKit, clothesTypes, said);
		}

		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
		{
			if (!sideKit)
				continue;
			RK29_KitComposition comp = sideKit.Composition();
			if (!comp)
				continue;

			string otherSide;
			if (sideOfFile.Find(sideKit.m_sComposition, otherSide) && otherSide != sideKit.m_sSideFactionKey)
				RK29_LintReport.Complain(string.Format("kit file %1 is used by sides '%2' and '%3' - guns and clothes"
					+ " come from the side's roster, so give each side its own file", sideKit.m_sComposition,
					otherSide, sideKit.m_sSideFactionKey), said);
			sideOfFile.Set(sideKit.m_sComposition, sideKit.m_sSideFactionKey);

			array<string> held = heldBySide.Get(sideKit.m_sSideFactionKey);
			if (comp.m_aWeapons)
			{
				foreach (RK29_WeaponSlot slot : comp.m_aWeapons)
				{
					if (slot)
						ComplainIfSlotWrong(setup, sideKit, slot, gunTypes, gunsTaken, held, said);
				}
			}
			if (comp.m_aClothing)
			{
				array<string> takenHere = {};
				foreach (RK29_ClothingSlot worn : comp.m_aClothing)
				{
					if (!worn)
						continue;
					RK29_LintClothes.ComplainIfClothingSlotWrong(setup, sideKit, worn, clothesTypes, clothesTaken, held, said);
					ComplainIfTypeTakenTwice(sideKit, worn, takenHere, said);
					RK29_LintClothes.TallyWornStarts(sideKit, comp, worn, hits, misses);
				}
			}
		}

		foreach (string miss : misses)
		{
			if (!hits.Contains(miss))
				RK29_LintReport.Complain(miss, said);
		}

		foreach (string gunType : gunTypes)
		{
			if (!gunsTaken.Contains(gunType))
				RK29_LintReport.Warn(string.Format("no weapon slot takes the roster gun type '%1'", gunType), warned);
		}
		foreach (RK29_ChoiceGroup g : setup.m_aChoiceGroups)
		{
			RK29_GarmentAttachmentGroup list = RK29_GarmentAttachmentGroup.Cast(g);
			if (list && list.m_aTypes)
				clothesTaken.InsertAll(list.m_aTypes);
		}
		foreach (string clothesType : clothesTypes)
		{
			if (!clothesTaken.Contains(clothesType))
				RK29_LintReport.Warn(string.Format("no clothing slot or list takes the roster clothes type '%1'", clothesType),
					warned);
		}

		foreach (string side : sides)
		{
			RK29_SideKit first = RK29_LintContext.FirstKitOf(setup, side);
			if (!first || !first.m_aSideDefaultList)
				continue;
			array<string> sideHolds = heldBySide.Get(side);
			foreach (string startId : first.m_aSideDefaultList)
			{
				if (!sideHolds.Contains(startId))
					RK29_LintReport.Complain(string.Format("side '%1' starts on '%2', which none of its kits has", side,
						startId), said);
			}
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 mistake(s) in the rosters' guns and clothes,"
				+ " and the slots that take them", said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSideGunsWrong(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull array<string> outTypes, notnull array<string> said)
	{
		if (!sideKit.m_aSideGuns)
			return;

		array<string> own = {};
		foreach (RK29_SideGuns guns : sideKit.m_aSideGuns)
		{
			if (!guns)
				continue;
			string place = string.Format("side '%1' gun type '%2'", sideKit.m_sSideFactionKey, guns.m_sType);
			if (guns.m_sType == "")
				RK29_LintReport.Complain(place + " has no m_sType, so no slot can ask for it", said);
			else if (own.Contains(guns.m_sType))
				RK29_LintReport.Complain(place + " is written twice - only the first is read", said);
			own.Insert(guns.m_sType);
			if (!outTypes.Contains(guns.m_sType))
				outTypes.Insert(guns.m_sType);

			ComplainIfNoSuchGun(setup, guns.m_aGuns, place, said, true);
			ComplainIfBadgeGunsWrong(setup, guns.m_aBadgeGuns, place, said);
			ComplainIfNoSuchGun(setup, guns.m_aDonorGuns, place, said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfBadgeGunsWrong(notnull RK29_KitSetup setup,
		array<ref RK29_BadgeGuns> badges, string place, notnull array<string> said)
	{
		if (!badges)
			return;

		foreach (RK29_BadgeGuns badge : badges)
		{
			if (!badge)
				continue;
			if (badge.m_eBadge == RK29_EBadge.NONE)
				RK29_LintReport.Complain(place + " has badge guns without a badge - pick one in m_eBadge", said);
			if (!badge.m_aGuns || badge.m_aGuns.IsEmpty())
				RK29_LintReport.Complain(string.Format("%1 has badge '%2' but no gun for it", place,
					RK29_Badges.NameOf(badge.m_eBadge)), said);
			ComplainIfNoSuchGun(setup, badge.m_aGuns, place, said);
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
				RK29_LintReport.Complain(string.Format("%1 names gun '%2', which is not in RK29_Weapons.conf", place, id),
					said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSlotWrong(notnull RK29_KitSetup setup, notnull RK29_SideKit sideKit,
		notnull RK29_WeaponSlot slot, notnull array<string> types, notnull array<string> outTaken,
		notnull array<string> outHeld, notnull array<string> said)
	{
		string place = string.Format("kit '%1' weapon slot '%2'", sideKit.m_sKitName, slot.m_sId);
		if (slot.m_sId == "")
			RK29_LintReport.Complain(place + " has no m_sId", said);

		if (slot.m_aTypes)
		{
			foreach (string type : slot.m_aTypes)
			{
				if (type == RK29_KitResolve.NONE_ENTRY)
					continue;
				if (!types.Contains(type))
					RK29_LintReport.Complain(string.Format("%1 takes gun type '%2', which no roster has", place, type), said);
				if (!outTaken.Contains(type))
					outTaken.Insert(type);
			}
		}
		ComplainIfNoSuchGun(setup, slot.m_aGuns, place, said, true);
		ComplainIfBadgeGunsWrong(setup, slot.m_aBadgeGuns, place, said);
		ComplainIfNoSuchGun(setup, slot.m_aDonorGuns, place, said);

		RK29_SlotGuns made = RK29_SlotGuns.Make(slot, sideKit);
		RK29_LintNames.ComplainIfGroupReserved(made, place, said);
		RK29_LintContext.CollectWeaponIds(made, outHeld);
		array<string> seen = {};
		foreach (RK29_ChoiceEntryBase e : made.m_aEntries)
		{
			RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e);
			if (!gun)
				continue;
			if (seen.Contains(gun.m_sWeapon))
				RK29_LintReport.Complain(string.Format("%1 has gun '%2' more than once - the first is kept, with its"
					+ " marks", place, gun.m_sWeapon), said);
			seen.Insert(gun.m_sWeapon);
		}
		if (made.m_aEntries.IsEmpty())
			RK29_LintReport.Complain(place + " has no gun at all - to leave it empty on purpose, give it \"none\"", said);
		if (!slot.m_aDefaultList)
			return;

		foreach (string startId : slot.m_aDefaultList)
		{
			if (!RK29_SlotFill.Holds(made, startId))
				RK29_LintReport.Complain(string.Format("%1 starts on '%2', which it does not hold", place, startId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfTypeTakenTwice(notnull RK29_SideKit sideKit,
		notnull RK29_ClothingSlot slot, notnull array<string> taken, notnull array<string> said)
	{
		if (!slot.m_aTypes)
			return;

		foreach (string type : slot.m_aTypes)
		{
			if (type == RK29_KitResolve.NONE_ENTRY)
				continue;
			if (taken.Contains(type))
				RK29_LintReport.Complain(string.Format("kit '%1' clothing slot '%2' takes clothes type '%3', which the kit"
					+ " already takes - a change or rule naming it reaches only the first", sideKit.m_sKitName,
					slot.m_sSlot, type), said);
			taken.Insert(type);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void VerifyWeaponSlots(notnull RK29_KitSetup setup,
		notnull map<string, ref array<RK29_WeaponDef>> reach)
	{
		array<string> said = {};
		array<string> warned = {};

		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
		{
			if (!sideKit)
				continue;
			RK29_KitComposition comp = sideKit.Composition();
			if (!comp || !comp.m_aSlotGuns)
				continue;
			array<RK29_OverrideSubstitute> subs = {};
			RK29_KitOverrides.CollectSubstitutions(sideKit, comp, setup, subs);
			foreach (RK29_SlotGuns slot : comp.m_aSlotGuns)
			{
				ComplainIfSlotSightsCompete(setup, sideKit, subs, slot, said);
			}
			WarnIfInheritedDropped(sideKit.m_sComposition, comp, warned);
		}

		RK29_LintAttachments.WarnIfAttachmentsOfferedNowhere(setup, reach, warned);

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 mistake(s) in what the weapon slots offer"
				+ " to fit", said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSlotSightsCompete(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull array<RK29_OverrideSubstitute> subs,
		notnull RK29_SlotGuns slot, notnull array<string> said)
	{
		array<RK29_WeaponDef> guns = {};
		RK29_LintKit.CollectSlotDefs(setup, subs, slot, guns);
		foreach (RK29_WeaponDef wdef : guns)
		{
			array<string> named = {};
			RK29_LintContext.CollectNamed(slot.m_aAttachments, named);
			array<string> sights = {};
			foreach (string gid : named)
			{
				string useId = RK29_LintKit.SubstitutedOnGun(setup, subs, wdef, gid);
				RK29_AttachmentGroup att = RK29_AttachmentGroup.Cast(setup.FindChoiceGroup(useId));
				if (att && att.m_bEnabled && att.m_bIsOpticsPoint && !sights.Contains(useId))
					sights.Insert(useId);
			}
			if (sights.Count() > 1)
				RK29_LintReport.Complain(string.Format("kit '%1' weapon slot '%2' offers two sight lists, '%3' and"
					+ " '%4', on one gun - both want its one optic seat; offer one, and swap it for"
					+ " the other with an override's substitution where a kit needs the other",
					sideKit.m_sKitName, slot.m_sId, sights[0], sights[1]), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnIfInheritedDropped(ResourceName composition,
		notnull RK29_KitComposition comp, notnull array<string> warned)
	{
		array<ref RK29_KitComposition> chain = {};
		array<ResourceName> files = {};
		RK29_LintKit.LoadAncestors(composition, chain, files);

		RK29_KitComposition child = comp;
		ResourceName file = composition;
		foreach (int i, RK29_KitComposition parent : chain)
		{
			WarnIfKindsDropped(child, file, parent, warned);
			WarnIfListsDropped(child.m_aItems, parent.m_aItems, "m_aItems", file, warned);
			WarnIfListsDropped(child.m_aGearSets, parent.m_aGearSets, "m_aGearSets", file, warned);
			child = parent;
			file = files[i];
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnIfListsDropped(array<string> mine, array<string> inherited, string field,
		ResourceName file, notnull array<string> warned)
	{
		array<string> dropped = {};
		CollectDropped(mine, inherited, dropped);
		if (!dropped.IsEmpty())
			RK29_LintReport.Warn(string.Format("%1 writes %2 with a bare brace, which replaces the lists it inherits and"
				+ " drops '%3' - put a \"+\" before the brace to add a list, or take one away with an"
				+ " override's substitution", file, field, SCR_StringHelper.Join("', '", dropped)), warned);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectDropped(array<string> mine, array<string> inherited,
		notnull array<string> outDropped)
	{
		if (!inherited)
			return;
		foreach (string id : inherited)
		{
			if (id != "" && (!mine || !mine.Contains(id)))
				outDropped.Insert(id);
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
			if (!mine || !inherited)
				continue;

			array<string> dropped = {};
			CollectDropped(mine.m_aAttachments, inherited.m_aAttachments, dropped);
			if (!dropped.IsEmpty())
				RK29_LintReport.Warn(string.Format("%1 writes the m_aAttachments of weapon slot '%2' with a bare"
					+ " brace, which replaces the lists it inherits and drops '%3' - put a \"+\""
					+ " before the brace to add a list, or swap one for another with an override's"
					+ " substitution", file, mine.m_sId, SCR_StringHelper.Join("', '", dropped)),
					warned);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void VerifySpecialties(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		if (setup.FindChoiceGroup(RK29_OfferBuilder.SPECIALTY_GROUP))
			RK29_LintReport.Complain(string.Format("RK29_Choices.conf has a list called '%1', which is what the"
				+ " specialty pick is called", RK29_OfferBuilder.SPECIALTY_GROUP), said);
		foreach (RK29_SideKit sideKit : setup.m_aKits)
		{
			if (!sideKit)
				continue;
			RK29_KitComposition comp = sideKit.Composition();
			if (!comp || !comp.m_aSpecialties)
				continue;

			ComplainIfSlotTwice(sideKit.m_sKitName, comp, said);
			array<string> ids = {};
			foreach (RK29_Specialty specialty : comp.m_aSpecialties)
			{
				if (!specialty)
					continue;
				string place = "kit '" + sideKit.m_sKitName + "'";
				if (specialty.m_sId == "")
					RK29_LintReport.Complain(place + " has a specialty with no m_sId", said);
				else if (ids.Contains(specialty.m_sId))
					RK29_LintReport.Complain(string.Format("%1 has two specialties called '%2'", place, specialty.m_sId),
						said);
				ids.Insert(specialty.m_sId);
				RK29_LintReport.ComplainIfReserved("specialty id", specialty.m_sId, ";:|", place, said);
			}
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 specialty mistake(s)", said.Count()),
				LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! Joining a specialty also joins two slots of one name, which hides the mistake from every other check.
	protected static void ComplainIfSlotTwice(string kitName, notnull RK29_KitComposition comp,
		notnull array<string> said)
	{
		array<string> names = {};
		if (comp.m_aWeapons)
		{
			foreach (RK29_WeaponSlot slot : comp.m_aWeapons)
			{
				if (slot)
					names.Insert(slot.m_sId);
			}
		}
		if (comp.m_aClothing)
		{
			foreach (RK29_ClothingSlot worn : comp.m_aClothing)
			{
				if (worn)
					names.Insert(worn.m_sSlot);
			}
		}
		foreach (int i, string name : names)
		{
			if (names.Find(name) != i)
				RK29_LintReport.Complain(string.Format("kit '%1' has slot '%2' twice", kitName, name), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void VerifyDefaultKits(notnull RK29_KitSetup setup)
	{
		map<string, string> defaults = new map<string, string>();
		foreach (RK29_SideKit sideKit : setup.m_aKits)
		{
			if (sideKit && sideKit.m_sSideDefaultRole != "" && !defaults.Contains(sideKit.m_sSideFactionKey))
				defaults.Set(sideKit.m_sSideFactionKey, sideKit.m_sSideDefaultRole);
		}

		array<string> said = {};
		foreach (string factionKey, string role : defaults)
		{
			if (RK29_LintContext.SideHasRole(setup, factionKey, role))
				continue;
			RK29_LintReport.Complain(string.Format("side '%1' starts on role '%2', which no kit of that side is - its"
				+ " players start on its first offered kit instead", factionKey, role), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A kit's own lines: a list or slot named twice is taken once.
	static void VerifyKitLines(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
		{
			if (!sideKit)
				continue;
			RK29_KitComposition comp = sideKit.Composition();
			if (!comp)
				continue;

			if (comp.m_UIInfo && comp.m_UIInfo.GetFactionKey() != "")
				RK29_LintReport.Complain(string.Format("kit '%1' states the side '%2' in its UI info - leave it out, the"
					+ " roster that lists the kit says its side", sideKit.m_sKitName,
					comp.m_UIInfo.GetFactionKey()), said);
			if (comp.m_aTraits && comp.m_aTraits.Contains(RK29_ETrait.NONE))
				RK29_LintReport.Complain(string.Format("kit '%1' has a trait row left on NONE", sideKit.m_sKitName), said);

			array<RK29_ChoiceGroup> lists = {};
			array<RK29_OverrideSubstitute> asWritten = {};
			RK29_LintKit.CollectKitGroups(setup, comp, asWritten, lists);

			array<RK29_Override> overrides = {};
			RK29_KitOverrides.CollectOverrides(sideKit, comp, setup, overrides);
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
					RK29_LintReport.Complain(string.Format("kit '%1' names list '%2' twice - the second is ignored",
						sideKit.m_sKitName, def.m_sId), said);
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
	//! A role's opt-out holds on every side, so a side without that rule is normal there.
	static void VerifySideOptOuts(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		array<string> anySide = {};
		foreach (RK29_SideKit any : setup.m_aKits)
		{
			if (any)
				CollectSideRuleIds(setup, any, anySide);
		}

		foreach (RK29_SideKit sideKit : setup.m_aKits)
		{
			if (!sideKit)
				continue;
			RK29_KitComposition comp = sideKit.Composition();
			if (!comp || !comp.m_aSideOptOuts)
				continue;

			array<string> ownSide = {};
			CollectSideRuleIds(setup, sideKit, ownSide);
			array<string> fromRole = {};
			bool roleKnown = CollectRoleOptOuts(sideKit.m_sComposition, fromRole);

			foreach (string optOut : comp.m_aSideOptOuts)
			{
				if (!anySide.Contains(optOut))
					RK29_LintReport.Complain(string.Format("kit '%1' opts out of '%2', which no side's roster states"
						+ " - nothing is switched off", sideKit.m_sKitName, optOut), said);
				else if (roleKnown && !fromRole.Contains(optOut) && !ownSide.Contains(optOut))
					RK29_LintReport.Complain(string.Format("kit '%1' opts out of '%2', which its own side does not"
						+ " state - nothing is switched off", sideKit.m_sKitName, optOut), said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectSideRuleIds(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull array<string> outIds)
	{
		array<RK29_Override> side = {};
		RK29_KitOverrides.CollectSteps(sideKit.m_aSideOverrides, setup, side);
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
}
