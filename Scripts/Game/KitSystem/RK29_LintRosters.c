//------------------------------------------------------------------------------------------------
//! Checks on what a side's roster names: guns, slots, kit files and default kits.
//------------------------------------------------------------------------------------------------
class RK29_LintRosters
{
	//------------------------------------------------------------------------------------------------
	static void VerifySideGear(notnull RK29_LintRun run)
	{
		RK29_KitSetup setup = run.m_Setup;
		array<string> gunTypes = {};
		array<string> gunsTaken = {};
		array<string> clothesTypes = {};
		array<string> clothesTaken = {};
		RK29_LintTally tally = new RK29_LintTally();
		map<string, ref array<string>> heldBySide = new map<string, ref array<string>>();
		map<ResourceName, string> sideOfFile = new map<ResourceName, string>();

		foreach (RK29_SideSetup side : setup.m_Sides.m_aAll)
		{
			array<string> none = {};
			heldBySide.Set(side.m_sFactionKey, none);
			ComplainIfSideGunsWrong(setup, side, gunTypes);
			RK29_LintClothes.ComplainIfSideClothesWrong(setup, side, clothesTypes);
		}

		foreach (RK29_LintKit kit : run.m_aKits)
		{
			RK29_SideKit sideKit = kit.m_SideKit;
			RK29_KitComposition comp = kit.m_Comp;

			string otherSide;
			if (sideOfFile.Find(sideKit.m_sComposition, otherSide) && otherSide != sideKit.FactionKey())
				RK29_LintReport.Complain(string.Format("kit file %1 is used by sides '%2' and '%3' - guns and clothes"
					+ " come from the side's roster, so give each side its own file", sideKit.m_sComposition,
					otherSide, sideKit.FactionKey()));
			sideOfFile.Set(sideKit.m_sComposition, sideKit.FactionKey());

			array<string> held = heldBySide.Get(sideKit.FactionKey());
			if (comp.m_aWeapons)
			{
				foreach (RK29_WeaponSlot slot : comp.m_aWeapons)
				{
					if (slot)
						ComplainIfSlotWrong(setup, sideKit, slot, gunTypes, gunsTaken, held);
				}
			}
			if (comp.m_aClothing)
			{
				array<string> takenHere = {};
				foreach (RK29_ClothingSlot worn : comp.m_aClothing)
				{
					if (!worn)
						continue;
					RK29_LintClothes.ComplainIfClothingSlotWrong(setup, sideKit, worn, clothesTypes, clothesTaken, held);
					ComplainIfTypeTakenTwice(sideKit, worn, takenHere);
					RK29_LintClothes.TallyWornStarts(sideKit, comp, worn, tally);
				}
			}
		}

		tally.Report();

		foreach (string gunType : gunTypes)
		{
			if (!gunsTaken.Contains(gunType))
				RK29_LintReport.Warn(string.Format("no weapon slot takes the roster gun type '%1'", gunType));
		}
		foreach (RK29_ChoiceGroup g : setup.m_ChoiceGroups.m_aAll)
		{
			RK29_GarmentAttachmentGroup list = RK29_GarmentAttachmentGroup.Cast(g);
			if (list && list.m_aTypes)
				clothesTaken.InsertAll(list.m_aTypes);
		}
		foreach (string clothesType : clothesTypes)
		{
			if (!clothesTaken.Contains(clothesType))
				RK29_LintReport.Warn(string.Format("no clothing slot or list takes the roster clothes type '%1'", clothesType));
		}

		foreach (RK29_SideSetup side : setup.m_Sides.m_aAll)
		{
			if (!side.m_aDefaultList)
				continue;
			array<string> sideHolds = heldBySide.Get(side.m_sFactionKey);
			foreach (string startId : side.m_aDefaultList)
			{
				if (!sideHolds.Contains(startId))
					RK29_LintReport.Complain(string.Format("side '%1' starts on '%2', which none of its kits has",
						side.m_sFactionKey, startId));
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSideGunsWrong(notnull RK29_KitSetup setup,
		notnull RK29_SideSetup side, notnull array<string> outTypes)
	{
		if (!side.m_aGuns)
			return;

		array<string> own = {};
		foreach (RK29_SideGuns guns : side.m_aGuns)
		{
			if (!guns)
				continue;
			string place = string.Format("side '%1' gun type '%2'", side.m_sFactionKey, guns.m_sType);
			if (guns.m_sType == "")
				RK29_LintReport.Complain(place + " has no m_sType, so no slot can ask for it");
			else if (own.Contains(guns.m_sType))
				RK29_LintReport.Complain(place + " is written twice - only the first is read");
			own.Insert(guns.m_sType);
			if (!outTypes.Contains(guns.m_sType))
				outTypes.Insert(guns.m_sType);

			ComplainIfNoSuchGun(setup, guns.m_aGuns, place, true);
			ComplainIfBadgeGunsWrong(setup, guns.m_aBadgeGuns, place);
			ComplainIfNoSuchGun(setup, guns.m_aDonorGuns, place);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfBadgeGunsWrong(notnull RK29_KitSetup setup,
		array<ref RK29_BadgeGuns> badges, string place)
	{
		if (!badges)
			return;

		foreach (RK29_BadgeGuns badge : badges)
		{
			if (!badge)
				continue;
			if (badge.m_eBadge == RK29_EBadge.NONE)
				RK29_LintReport.Complain(place + " has badge guns without a badge - pick one in m_eBadge");
			if (!badge.m_aGuns || badge.m_aGuns.IsEmpty())
				RK29_LintReport.Complain(string.Format("%1 has badge '%2' but no gun for it", place,
					RK29_Badges.NameOf(badge.m_eBadge)));
			ComplainIfNoSuchGun(setup, badge.m_aGuns, place);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfNoSuchGun(notnull RK29_KitSetup setup, array<string> guns,
		string place, bool noneAllowed = false)
	{
		if (!guns)
			return;

		foreach (string id : guns)
		{
			if (id == RK29_EntryNone.ID && noneAllowed)
				continue;
			if (!setup.m_Weapons.Find(id))
				RK29_LintReport.Complain(string.Format("%1 names gun '%2', which is not in RK29_Weapons.conf", place, id));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSlotWrong(notnull RK29_KitSetup setup, notnull RK29_SideKit sideKit,
		notnull RK29_WeaponSlot slot, notnull array<string> types, notnull array<string> outTaken,
		notnull array<string> outHeld)
	{
		string place = string.Format("kit '%1' weapon slot '%2'", sideKit.m_sKitName, slot.m_sId);
		if (slot.m_sId == "")
			RK29_LintReport.Complain(place + " has no m_sId");

		if (slot.m_aTypes)
		{
			foreach (string type : slot.m_aTypes)
			{
				if (type == RK29_EntryNone.ID)
					continue;
				if (!types.Contains(type))
					RK29_LintReport.Complain(string.Format("%1 takes gun type '%2', which no roster has", place, type));
				if (!outTaken.Contains(type))
					outTaken.Insert(type);
			}
		}
		ComplainIfNoSuchGun(setup, slot.m_aGuns, place, true);
		ComplainIfBadgeGunsWrong(setup, slot.m_aBadgeGuns, place);
		ComplainIfNoSuchGun(setup, slot.m_aDonorGuns, place);

		RK29_SlotGuns made = RK29_SlotGuns.Make(slot, sideKit);
		RK29_LintNames.ComplainIfGroupReserved(made, place);
		RK29_LintContext.CollectWeaponIds(made, outHeld);
		array<string> seen = {};
		foreach (RK29_ChoiceEntryBase e : made.m_aEntries)
		{
			RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e);
			if (!gun)
				continue;
			if (seen.Contains(gun.m_sWeapon))
				RK29_LintReport.Complain(string.Format("%1 has gun '%2' more than once - the first is kept, with its"
					+ " marks", place, gun.m_sWeapon));
			seen.Insert(gun.m_sWeapon);
		}
		if (made.m_aEntries.IsEmpty())
			RK29_LintReport.Complain(place + " has no gun at all - to leave it empty on purpose, give it \"none\"");
		if (!slot.m_aDefaultList)
			return;

		foreach (string startId : slot.m_aDefaultList)
		{
			if (!RK29_SlotFill.Holds(made, startId))
				RK29_LintReport.Complain(string.Format("%1 starts on '%2', which it does not hold", place, startId));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfTypeTakenTwice(notnull RK29_SideKit sideKit,
		notnull RK29_ClothingSlot slot, notnull array<string> taken)
	{
		if (!slot.m_aTypes)
			return;

		foreach (string type : slot.m_aTypes)
		{
			if (type == RK29_EntryNone.ID)
				continue;
			if (taken.Contains(type))
				RK29_LintReport.Complain(string.Format("kit '%1' clothing slot '%2' takes clothes type '%3', which the kit"
					+ " already takes - a change or rule naming it reaches only the first", sideKit.m_sKitName,
					slot.m_sSlot, type));
			taken.Insert(type);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void VerifyWeaponSlots(notnull RK29_LintRun run, notnull RK29_LintReach reach)
	{
		foreach (RK29_LintKit kit : run.m_aKits)
		{
			RK29_SideKit sideKit = kit.m_SideKit;
			RK29_KitComposition comp = kit.m_Comp;
			if (!comp.m_aSlotGuns)
				continue;
			RK29_OfferContext ctx = kit.m_Ctx;
			foreach (RK29_SlotGuns slot : comp.m_aSlotGuns)
			{
				ComplainIfSlotSightsCompete(ctx, slot);
			}
			WarnIfInheritedDropped(sideKit.m_sComposition, comp);
		}

		RK29_LintAttachments.WarnIfAttachmentsOfferedNowhere(run.m_Setup, reach);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSlotSightsCompete(notnull RK29_OfferContext ctx, notnull RK29_SlotGuns slot)
	{
		array<RK29_WeaponDef> guns = {};
		RK29_LintKit.CollectSlotDefs(ctx, slot, guns);
		foreach (RK29_WeaponDef wdef : guns)
		{
			array<string> named = {};
			RK29_LintContext.CollectNamed(slot.m_aAttachments, named);
			array<string> sights = {};
			foreach (string gid : named)
			{
				string useId = RK29_LintKit.SubstitutedOnGun(ctx, wdef, gid);
				RK29_AttachmentGroup att = RK29_AttachmentGroup.Cast(ctx.m_Setup.m_ChoiceGroups.Find(useId));
				if (att && att.m_bEnabled && att.m_bIsOpticsPoint && !sights.Contains(useId))
					sights.Insert(useId);
			}
			if (sights.Count() > 1)
				RK29_LintReport.Complain(string.Format("kit '%1' weapon slot '%2' offers two sight lists, '%3' and"
					+ " '%4', on one gun - both want its one optic seat; offer one, and swap it for"
					+ " the other with an override's substitution where a kit needs the other",
					ctx.m_SideKit.m_sKitName, slot.m_sId, sights[0], sights[1]));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnIfInheritedDropped(ResourceName composition,
		notnull RK29_KitComposition comp)
	{
		array<ref RK29_KitComposition> chain = {};
		array<ResourceName> files = {};
		RK29_LintKit.LoadAncestors(composition, chain, files);

		RK29_KitComposition child = comp;
		ResourceName file = composition;
		foreach (int i, RK29_KitComposition parent : chain)
		{
			WarnIfKindsDropped(child, file, parent);
			WarnIfListsDropped(child.m_aItems, parent.m_aItems, "m_aItems", file);
			WarnIfListsDropped(child.m_aGearSets, parent.m_aGearSets, "m_aGearSets", file);
			child = parent;
			file = files[i];
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnIfListsDropped(array<string> mine, array<string> inherited, string field,
		ResourceName file)
	{
		array<string> dropped = {};
		CollectDropped(mine, inherited, dropped);
		if (!dropped.IsEmpty())
			RK29_LintReport.Warn(string.Format("%1 writes %2 with a bare brace, which replaces the lists it inherits and"
				+ " drops '%3' - put a \"+\" before the brace to add a list, or take one away with an"
				+ " override's substitution", file, field, SCR_StringHelper.Join("', '", dropped)));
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
		notnull RK29_KitComposition parent)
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
					+ " substitution", file, mine.m_sId, SCR_StringHelper.Join("', '", dropped)));
		}
	}

	//------------------------------------------------------------------------------------------------
	static void VerifySpecialties(notnull RK29_LintRun run)
	{
		RK29_KitSetup setup = run.m_Setup;
		if (setup.m_ChoiceGroups.Find(RK29_OfferBuilder.SPECIALTY_GROUP))
			RK29_LintReport.Complain(string.Format("RK29_Choices.conf has a list called '%1', which is what the"
				+ " specialty pick is called", RK29_OfferBuilder.SPECIALTY_GROUP));
		foreach (RK29_SideKit sideKit : setup.m_Kits.m_aAll)
		{
			if (!sideKit)
				continue;
			RK29_KitComposition comp = sideKit.Composition();
			if (!comp || !comp.m_aSpecialties)
				continue;

			ComplainIfSlotTwice(sideKit.m_sKitName, comp);
			array<string> ids = {};
			foreach (RK29_Specialty specialty : comp.m_aSpecialties)
			{
				if (!specialty)
					continue;
				string place = "kit '" + sideKit.m_sKitName + "'";
				if (specialty.m_sId == "")
					RK29_LintReport.Complain(place + " has a specialty with no m_sId");
				else if (ids.Contains(specialty.m_sId))
					RK29_LintReport.Complain(string.Format("%1 has two specialties called '%2'", place, specialty.m_sId));
				ids.Insert(specialty.m_sId);
				RK29_LintReport.ComplainIfReserved("specialty id", specialty.m_sId, ";:|", place);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Joining a specialty also joins two slots of one name, which hides the mistake from every other check.
	protected static void ComplainIfSlotTwice(string kitName, notnull RK29_KitComposition comp)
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
				RK29_LintReport.Complain(string.Format("kit '%1' has slot '%2' twice", kitName, name));
		}
	}

	//------------------------------------------------------------------------------------------------
	static void VerifyDefaultKits(notnull RK29_LintRun run)
	{
		foreach (RK29_SideSetup side : run.m_Setup.m_Sides.m_aAll)
		{
			if (side.m_sDefaultRole != "" && !RK29_LintContext.SideHasRole(run.m_Setup, side.m_sFactionKey, side.m_sDefaultRole))
				RK29_LintReport.Complain(string.Format("side '%1' starts on role '%2', which no kit of that side is - its"
					+ " players start on its first offered kit instead", side.m_sFactionKey, side.m_sDefaultRole));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A list named twice is taken once.
	static void VerifyKitLines(notnull RK29_LintRun run)
	{
		RK29_KitSetup setup = run.m_Setup;
		foreach (RK29_LintKit kit : run.m_aKits)
		{
			RK29_SideKit sideKit = kit.m_SideKit;
			RK29_KitComposition comp = kit.m_Comp;

			if (comp.m_UIInfo && comp.m_UIInfo.GetFactionKey() != "")
				RK29_LintReport.Complain(string.Format("kit '%1' states the side '%2' in its UI info - leave it out, the"
					+ " roster that lists the kit says its side", sideKit.m_sKitName,
					comp.m_UIInfo.GetFactionKey()));
			if (comp.m_aTraits && comp.m_aTraits.Contains(RK29_ETrait.NONE))
				RK29_LintReport.Complain(string.Format("kit '%1' has a trait row left on NONE", sideKit.m_sKitName));

			array<RK29_ChoiceGroup> lists = {};
			RK29_OfferContext asWritten = RK29_OfferContext.EveryTagOn(sideKit, setup);
			asWritten.m_aSubstitutes.Clear();
			RK29_LintKit.CollectKitGroups(asWritten, lists);

			foreach (RK29_Override step : asWritten.m_aOverrides)
			{
				if (!step.m_aAddGroups)
					continue;
				foreach (string addId : step.m_aAddGroups)
					lists.Insert(setup.m_ChoiceGroups.Find(addId));
			}

			array<string> ids = {};
			foreach (RK29_ChoiceGroup def : lists)
			{
				if (!def || !def.m_bEnabled || def.m_sId == "")
					continue;
				if (ids.Contains(def.m_sId))
				{
					RK29_LintReport.Complain(string.Format("kit '%1' names list '%2' twice - the second is ignored",
						sideKit.m_sKitName, def.m_sId));
					continue;
				}
				ids.Insert(def.m_sId);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A role's opt-out holds on every side, so a side without that rule is normal there.
	static void VerifySideOptOuts(notnull RK29_LintRun run)
	{
		RK29_KitSetup setup = run.m_Setup;
		array<string> anySide = {};
		foreach (RK29_SideKit any : setup.m_Kits.m_aAll)
		{
			if (any)
				CollectSideRuleIds(setup, any, anySide);
		}

		foreach (RK29_SideKit sideKit : setup.m_Kits.m_aAll)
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
						+ " - nothing is switched off", sideKit.m_sKitName, optOut));
				else if (roleKnown && !fromRole.Contains(optOut) && !ownSide.Contains(optOut))
					RK29_LintReport.Complain(string.Format("kit '%1' opts out of '%2', which its own side does not"
						+ " state - nothing is switched off", sideKit.m_sKitName, optOut));
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectSideRuleIds(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull array<string> outIds)
	{
		array<RK29_Override> side = {};
		RK29_OfferContext.CollectSteps(sideKit.m_Side.m_aOverrides, setup, side);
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
