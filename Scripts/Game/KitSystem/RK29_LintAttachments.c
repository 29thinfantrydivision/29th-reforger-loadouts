//------------------------------------------------------------------------------------------------
//! Checks on attachments: fit rules, groups and seats.
//------------------------------------------------------------------------------------------------
class RK29_LintAttachments
{
	//------------------------------------------------------------------------------------------------
	static void VerifyFitRules(notnull RK29_KitSetup setup,
		notnull map<string, ref array<RK29_WeaponDef>> reach)
	{
		array<string> said = {};
		RK29_FitRuleIndex index = setup.FitRules();

		array<string> listIds = {};
		foreach (RK29_GearList list : setup.m_GearLists.m_aAll)
		{
			if (!list)
				continue;
			string place = "fit rule list '" + list.m_sId + "'";
			if (listIds.Contains(list.m_sId))
				RK29_LintReport.Complain(place + " is written twice", said);
			listIds.Insert(list.m_sId);
			if (index.ListReachesItself(RK29_GunNames.LIST + list.m_sId))
				RK29_LintReport.Complain(place + " contains itself", said);
			if (!RK29_FitRuleIndex.NamesAnything(list.m_aMembers))
				RK29_LintReport.Complain(place + " is empty", said);
			ComplainIfFitNamesWrong(setup, index, list.m_aMembers, FIT_ONE_KIND, place, said);
		}

		array<string> ruleIds = {};
		foreach (RK29_AttachmentRule attachmentRule : setup.m_AttachmentRules.m_aAll)
		{
			if (!attachmentRule)
				continue;
			string where = "attachment rule '" + attachmentRule.m_sId + "'";
			if (ruleIds.Contains(attachmentRule.m_sId))
				RK29_LintReport.Complain(where + " is written twice", said);
			ruleIds.Insert(attachmentRule.m_sId);

			if (!RK29_FitRuleIndex.NamesAnything(attachmentRule.m_aGear))
				RK29_LintReport.Complain(where + " names no gear", said);
			if (!RK29_FitRuleIndex.NamesAnything(attachmentRule.m_aOnlyOn)
				&& !RK29_FitRuleIndex.NamesAnything(attachmentRule.m_aNotOn))
				RK29_LintReport.Complain(where + " names no gun in m_aOnlyOn or m_aNotOn", said);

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
				RK29_LintReport.Complain(string.Format("attachment rules leave '%1' on no gun", attachmentId), said);
		}

		WarnIfFitRulesIdle(setup, index, reach, ruleIds, said);
	}

	//------------------------------------------------------------------------------------------------
	static void ComplainIfFitNamesWrong(notnull RK29_KitSetup setup,
		notnull RK29_FitRuleIndex index, array<string> names, int wanted, string place,
		notnull array<string> said)
	{
		if (!names)
			return;

		if (names.Contains(""))
			RK29_LintReport.Complain(place + " has an empty name", said);

		bool guns = false;
		bool attachments = false;
		array<string> ids = {};
		index.Expand(names, ids);
		foreach (string id : ids)
		{
			bool gun = RK29_LintContext.NamesAGun(setup, id);
			bool attachment = setup.FindAttachmentDef(id) != null;
			if (gun)
				guns = true;
			else if (attachment)
				attachments = true;

			if (!gun && !attachment)
			{
				if (names.Contains(id))
					RK29_LintReport.Complain(string.Format("%1 names '%2', %3", place, id,
						RK29_LintContext.WhyUnknown(setup, id, wanted)), said);
			}
			else if (wanted == FIT_GUNS && !gun)
			{
				RK29_LintReport.Complain(string.Format("%1 names attachment '%2' where it wants guns", place, id), said);
			}
			else if (wanted == FIT_ATTACHMENTS && !attachment)
			{
				RK29_LintReport.Complain(string.Format("%1 names gun '%2' where it wants attachments", place, id), said);
			}
		}
		if (wanted == FIT_ONE_KIND && guns && attachments)
			RK29_LintReport.Complain(place + " mixes guns and attachments", said);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool FitsSomeGun(notnull RK29_KitSetup setup, notnull RK29_FitRuleIndex index,
		notnull RK29_AttachmentDef def)
	{
		foreach (RK29_WeaponDef gun : setup.m_Weapons.m_aAll)
		{
			if (gun && index.RefusingRule(def, setup.GunNames(gun.m_sId)) == "")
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
			RK29_ChoiceGroup g = setup.m_ChoiceGroups.Find(groupId);
			if (!g)
				continue;
			array<string> ids = {};
			CollectAttachmentIds(g, ids);
			foreach (RK29_WeaponDef gun : guns)
			{
				foreach (string id : ids)
				{
					RK29_AttachmentDef def = setup.FindAttachmentDef(id);
					if (def && SeatsOn(gun, def))
						index.CollectRefusingRules(def, setup.GunNames(gun.m_sId), used);
				}
			}
		}

		foreach (RK29_WeaponDef gun : setup.m_Weapons.m_aAll)
		{
			if (!gun || gun.m_sPrefab == ResourceName.Empty)
				continue;
			array<ResourceName> parts = RK29_GunFacts.FilledPartsOf(gun.m_sPrefab);
			if (!parts)
				continue;
			foreach (ResourceName part : parts)
			{
				RK29_AttachmentDef def = setup.FindAttachmentByPrefab(part);
				if (def)
					index.CollectRefusingRules(def, setup.GunNames(gun.m_sId), used);
			}
		}

		foreach (string ruleId : ruleIds)
		{
			if (!used.Contains(ruleId))
				RK29_LintReport.Warn(string.Format("attachment rule '%1' takes nothing off any gun", ruleId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool SeatsOn(notnull RK29_WeaponDef gun, notnull RK29_AttachmentDef def)
	{
		return gun.m_sPrefab != ResourceName.Empty && def.m_sPrefab != ResourceName.Empty
			&& !RK29_GunFacts.WeaponRejectsAttachment(gun.m_sPrefab, def.m_sPrefab);
	}

	//------------------------------------------------------------------------------------------------
	static void CollectAttachmentReach(notnull RK29_KitSetup setup,
		notnull map<string, ref array<RK29_WeaponDef>> outReach,
		notnull map<string, string> outStandsIn, notnull map<string, ref array<string>> outKinds)
	{
		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
		{
			if (!sideKit)
				continue;
			RK29_KitComposition comp = sideKit.Composition();
			if (!comp || !comp.m_aSlotGuns)
				continue;
			RK29_OfferContext ctx = RK29_OfferContext.EveryTagOn(sideKit, setup);

			foreach (RK29_SlotGuns slot : comp.m_aSlotGuns)
			{
				array<RK29_WeaponDef> guns = {};
				RK29_LintKit.CollectSlotDefs(ctx, slot, guns);
				foreach (RK29_WeaponDef wdef : guns)
				{
					array<string> named = {};
					RK29_LintContext.CollectNamed(slot.m_aAttachments, named);
					AddKinds(wdef.m_sId, named, outKinds);
					foreach (string gid : named)
					{
						string useId = RK29_LintKit.SubstitutedOnGun(ctx, wdef, gid);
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
	static void AddKinds(string key, array<string> ids,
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
	static void VerifyAttachmentGroups(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		array<string> warned = {};
		array<string> sides = {};
		array<string> named = {};
		foreach (RK29_SideKit sideKit : setup.m_Kits.m_aAll)
		{
			if (!sideKit || sides.Contains(sideKit.FactionKey()))
				continue;
			sides.Insert(sideKit.FactionKey());
			if (!sideKit.m_Side.m_aAttachments || sideKit.m_Side.m_aAttachments.IsEmpty())
			{
				RK29_LintReport.Complain(string.Format("side '%1' names no attachment groups, so its guns get none - name"
					+ " them in its roster's m_aAttachments", sideKit.FactionKey()), said);
				continue;
			}
			ComplainIfSideAttachmentsWrong(setup, sideKit, named, said);
		}
		array<string> seenLists = {};
		foreach (RK29_AttachmentSetList shared : setup.m_AttachmentSetLists.m_aAll)
		{
			string sharedPlace = "shared attachment list '" + shared.m_sId + "'";
			RK29_LintReport.ComplainIfBadName(shared.m_sId, sharedPlace, said);
			if (seenLists.Contains(shared.m_sId))
				RK29_LintReport.Complain(sharedPlace + " is written twice", said);
			seenLists.Insert(shared.m_sId);
			if (setup.m_AttachmentSets.Find(shared.m_sId))
				RK29_LintReport.Complain(sharedPlace + " has the name of an attachment group, so rosters cannot name that"
					+ " group", said);
			if (!named.Contains(shared.m_sId))
				RK29_LintReport.Warn(sharedPlace + " is named by no roster, so nobody gets it", warned);
			if (!shared.m_aGroups || shared.m_aGroups.IsEmpty())
			{
				RK29_LintReport.Complain(sharedPlace + " holds no group", said);
				continue;
			}
			foreach (string groupId : shared.m_aGroups)
			{
				if (!setup.m_AttachmentSets.Find(groupId))
					RK29_LintReport.Complain(string.Format("%1 names group '%2', which RK29_Attachments.conf does not have",
						sharedPlace, groupId), said);
			}
		}

		array<string> seen = {};
		array<string> grouped = {};
		foreach (RK29_AttachmentSet given : setup.m_AttachmentSets.m_aAll)
		{
			string place = "attachment group '" + given.m_sId + "'";
			RK29_LintReport.ComplainIfBadName(given.m_sId, place, said);
			if (seen.Contains(given.m_sId))
				RK29_LintReport.Complain(place + " is written twice", said);
			seen.Insert(given.m_sId);
			if (!RK29_AttachmentGroup.Cast(setup.m_ChoiceGroups.Find(given.m_sList)))
				RK29_LintReport.Complain(string.Format("%1 goes into '%2', which is no attachment list of"
					+ " RK29_Choices.conf", place, given.m_sList), said);
			if (!named.Contains(given.m_sId))
				RK29_LintReport.Warn(place + " is named by no roster or shared list, so nobody gets it", warned);
			if (!given.m_aAttachments || given.m_aAttachments.IsEmpty())
			{
				RK29_LintReport.Complain(place + " holds no attachment", said);
				continue;
			}
			foreach (string id : given.m_aAttachments)
			{
				if (!setup.FindAttachmentDef(id))
					RK29_LintReport.Complain(string.Format("%1 names '%2', which is not in RK29_Attachments.conf", place, id),
						said);
			}
			grouped.InsertAll(given.m_aAttachments);
		}
		foreach (RK29_AttachmentDef def : setup.m_Attachments.m_aAll)
		{
			if (!grouped.Contains(def.m_sId))
				RK29_LintReport.Warn("attachment '" + def.m_sId + "' is in no attachment group", warned);
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 attachment group mistake(s)", said.Count()),
				LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSideAttachmentsWrong(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull array<string> outNamed, notnull array<string> said)
	{
		string place = string.Format("side '%1' m_aAttachments", sideKit.FactionKey());
		array<string> groups = {};
		foreach (string id : sideKit.m_Side.m_aAttachments)
			setup.SpreadAttachments(id, groups);

		array<string> seen = {};
		map<string, string> groupOf = new map<string, string>();
		foreach (string groupId : groups)
		{
			if (seen.Contains(groupId))
			{
				RK29_LintReport.Complain(string.Format("%1 has group '%2' more than once, by name or in a shared list", place,
					groupId), said);
				continue;
			}
			seen.Insert(groupId);

			RK29_AttachmentSet given = setup.m_AttachmentSets.Find(groupId);
			if (!given && sideKit.m_Side.m_aAttachments.Contains(groupId))
				RK29_LintReport.Complain(string.Format("%1 names '%2', which is no group or shared list of"
					+ " RK29_Attachments.conf", place, groupId), said);
			if (!given || !given.m_aAttachments)
				continue;
			foreach (string attachmentId : given.m_aAttachments)
			{
				string row = given.m_sList + "/" + attachmentId;
				if (groupOf.Contains(row))
					RK29_LintReport.Complain(string.Format("%1 has '%2' twice in list '%3', from groups '%4' and '%5'", place,
						attachmentId, given.m_sList, groupOf.Get(row), groupId), said);
				groupOf.Set(row, groupId);
			}
		}
		outNamed.InsertAll(groups);
		outNamed.InsertAll(sideKit.m_Side.m_aAttachments);
	}

	//------------------------------------------------------------------------------------------------
	static void WarnIfAttachmentsOfferedNowhere(notnull RK29_KitSetup setup,
		notnull map<string, ref array<RK29_WeaponDef>> reach, notnull array<string> warned)
	{
		array<string> offered = {};
		foreach (string groupId, array<RK29_WeaponDef> guns : reach)
		{
			RK29_ChoiceGroup reached = setup.m_ChoiceGroups.Find(groupId);
			if (reached && !guns.IsEmpty())
				CollectAttachmentIds(reached, offered);
		}

		foreach (RK29_ChoiceGroup g : setup.m_ChoiceGroups.m_aAll)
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
				RK29_LintReport.Warn(string.Format("attachment list '%1' holds '%2', which no kit offers on any gun"
					+ " - name the list in a weapon slot's m_aAttachments, or give their groups another m_sList",
					att.m_sId, SCR_StringHelper.Join("', '", nowhere)), warned);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddAttachmentReach(notnull RK29_KitSetup setup, string groupId,
		notnull RK29_WeaponDef wdef, notnull map<string, ref array<RK29_WeaponDef>> outReach)
	{
		RK29_AttachmentGroup att = RK29_AttachmentGroup.Cast(setup.m_ChoiceGroups.Find(groupId));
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
	protected static bool GunKeeps(notnull RK29_KitSetup setup, notnull RK29_WeaponDef wdef,
		notnull RK29_AttachmentDef adef)
	{
		return SeatsOn(wdef, adef)
			&& setup.FitRules().RefusingRule(adef, setup.GunNames(wdef.m_sId)) == "";
	}

	//------------------------------------------------------------------------------------------------
	//! One group is one seat. An attachment group's seat is derived from its entries, so an
	//! author cannot name the wrong one - but can name two, and a list holding an optic and a
	//! bayonet has no single seat: SharesSeatWith would call it a sibling of both points at once.
	//! Asked per weapon, since "same seat" has no meaning without one: the optics group offers
	//! carry-handle and AK dovetail sights together and is coherent, so each weapon is run only
	//! against the entries it does not refuse.
	static void VerifyAttachmentSeats(notnull RK29_KitSetup setup,
		notnull map<string, ref array<RK29_WeaponDef>> reach, notnull map<string, string> standsIn,
		notnull map<string, ref array<string>> gunKinds)
	{
		array<string> said = {};
		array<string> warned = {};
		foreach (string gid, array<RK29_WeaponDef> reached : reach)
		{
			RK29_AttachmentGroup att = RK29_AttachmentGroup.Cast(setup.m_ChoiceGroups.Find(gid));
			array<string> ids = {};
			CollectAttachmentIds(att, ids);
			foreach (RK29_WeaponDef wdef : reached)
			{
				string replaced = standsIn.Get(wdef.m_sId + ":" + gid);
				array<string> kinds = gunKinds.Get(wdef.m_sId);
				// the harm is entirely in SharesSeatWith, whose only callers clear a sibling
				// group's pick - with no sibling on either seat there is nothing to misfire.
				// The SVD is the live case: RHS bolts slot_akOptics beside the rifle's own
				// Dovetail.
				array<string> siblingSeats = {};
				SeatsOfOtherGroups(setup, wdef, kinds, gid, replaced, siblingSeats);
				ComplainIfTwoSeats(setup, wdef, gid, ids, siblingSeats, said);
			}
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 attachment list(s) ask about TWO"
				+ " seats on one weapon. A list is ONE point: picking in it bares its sibling"
				+ " tiers on that point, and the inspection screen offers it wherever any entry"
				+ " fits. Give the odd ones a list of their own in RK29_Choices.conf and a"
				+ " group with that m_sList", said.Count()),
				LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! Every seat, on this gun, that some other attachment group of the same weapon takes. Read
	//! off the lists every slot reaching the gun names rather than an offer; a group a role swaps
	//! in is asked against the weapon's other groups, never against the one it replaces.
	protected static void SeatsOfOtherGroups(notnull RK29_KitSetup setup,
		notnull RK29_WeaponDef wdef, array<string> groupIds, string exceptGroupId,
		string replacedGroupId, notnull array<string> outSeats)
	{
		if (!groupIds)
			return;

		RK29_AttachmentGroup asked = RK29_AttachmentGroup.Cast(setup.m_ChoiceGroups.Find(exceptGroupId));
		foreach (string gid : groupIds)
		{
			if (gid == exceptGroupId || gid == replacedGroupId)
				continue;
			RK29_AttachmentGroup other = RK29_AttachmentGroup.Cast(setup.m_ChoiceGroups.Find(gid));
			if (!other || !other.m_bEnabled)
				continue;
			if (asked && asked.m_bIsOpticsPoint && other.m_bIsOpticsPoint)
				continue;

			array<string> ids = {};
			CollectAttachmentIds(other, ids);
			foreach (string aid : ids)
			{
				RK29_AttachmentDef adef = setup.FindAttachmentDef(aid);
				if (!adef || !GunKeeps(setup, wdef, adef))
					continue;

				array<string> seats = {};
				RK29_GunFacts.SeatsTakenOn(wdef.m_sPrefab, adef.m_sPrefab, seats);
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
				if (RK29_GunFacts.MountFits(mine, theirs)
					|| RK29_GunFacts.MountFits(theirs, mine))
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
		string groupId, notnull array<string> attachmentIds, notnull array<string> siblingSeats,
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
			if (!adef || !GunKeeps(setup, wdef, adef))
				continue;

			RK29_GunFacts.SeatsTakenOn(wdef.m_sPrefab, adef.m_sPrefab, seats);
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

			RK29_LintReport.Complain(string.Format("attachment list '%1' asks about two"
				+ " seats on weapon '%2': '%3' takes %4 while '%5' takes %6",
				groupId, wdef.m_sId, anchorId, anchorSeats[0], aid, seats[0]), said);
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Parked entries skipped. No faction filter: the gun refuses a wrong-faction entry anyway.
	protected static void CollectAttachmentIds(notnull RK29_ChoiceGroup g,
		notnull array<string> outIds)
	{
		array<RK29_EntryAttachment> rows = {};
		AppendAttachmentRows(g, rows);
		foreach (RK29_EntryAttachment row : rows)
		{
			if (!outIds.Contains(row.m_sAttachment))
				outIds.Insert(row.m_sAttachment);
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
	static const int FIT_ONE_KIND = 0;
	static const int FIT_GUNS = 1;
	static const int FIT_ATTACHMENTS = 2;
}
