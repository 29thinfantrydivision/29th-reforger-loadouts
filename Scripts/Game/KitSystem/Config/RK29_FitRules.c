//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_GearList
{
	[Attribute(desc: "What the rules and other lists call this list, with \"list.\" in front: list.low_sights_blocked. Say what the gear IS, never which side carries it: low_sights_blocked, low_mount_sights", category: "29th")]
	string m_sId;

	[Attribute(desc: "Guns or attachment ids, never both, other lists of the same kind (list.low_mount_sights) and attachment groups of RK29_Attachments.conf (group.russian_rail_scopes). A gun goes by its id, or a type or tag (tag.carbine). A gun or attachment id covers its versions (the weapon and attachment versions files); a version named here covers only itself. A gun that is its own definition rather than a version - a grenade launcher model, a suppressed model - is named on its own", category: "29th")]
	ref array<string> m_aMembers;

	//------------------------------------------------------------------------------------------------
	string Id()
	{
		return m_sId;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_AttachmentRule
{
	[Attribute(desc: "The reason, as a name: mdo_is_the_m240s", category: "29th")]
	string m_sId;

	[Attribute(desc: "Attachment ids, attachment groups of RK29_Attachments.conf (group.m240_scopes) or attachment lists (list.low_mount_sights) this rule limits", category: "29th")]
	ref array<string> m_aGear;

	[Attribute(desc: "Guns, each by its id (m240), a type or tag (tag.carbine) or a gun list (list.low_sights_blocked): the gear is offered on these guns and no others. Empty = no such limit; a name that turns out to hold no gun keeps the gear off every gun. A gun missing from here loses the gear, which shows in the picker", category: "29th")]
	ref array<string> m_aOnlyOn;

	[Attribute(desc: "Guns, each by its id (m240), a type or tag (tag.carbine) or a gun list (list.low_sights_blocked): the gear is never offered on these guns. A gun missing from here keeps the gear, and nothing says so", category: "29th")]
	ref array<string> m_aNotOn;

	//------------------------------------------------------------------------------------------------
	string Id()
	{
		return m_sId;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_GearRule
{
	[Attribute(desc: "The reason, as a name: mg_harness_is_for_belt_feds", category: "29th")]
	string m_sId;

	[Attribute(desc: "Garment ids this rule limits, from the garment catalog. A garment named here covers its versions", category: "29th")]
	ref array<string> m_aGear;

	[Attribute(desc: "Guns, each by its id (m240), a type or tag (tag.carbine) or a gun list (list.low_sights_blocked): the garment can be worn with these guns and no others. A gun id covers its versions. Taking no gun at all from the list these guns are in leaves the garment free. A gun missing from here greys the garment out, which shows in the picker", category: "29th")]
	ref array<string> m_aOnlyWith;

	//------------------------------------------------------------------------------------------------
	string Id()
	{
		return m_sId;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class RK29_FitRuleCatalog : RK29_Catalog
{
	[Attribute(desc: "Named lists of guns or of attachments, for the rules", category: "29th")]
	ref array<ref RK29_GearList> m_aLists;

	[Attribute(desc: "Which attachments a gun may take, beyond what it can physically seat. Clothes have their own list, m_aGearRules. Every rule naming an attachment must allow the gun. Rules only take rows away from what a gun's lists offer, never add any, and they never look at the side or the role carrying the gun - a balance limit belongs in the kit's overrides", category: "29th")]
	ref array<ref RK29_AttachmentRule> m_aAttachmentRules;

	[Attribute(desc: "Which clothes can only be worn with certain guns, on every kit of every side. Every rule naming a garment must allow the gun. A rule greys the garment out in the picker, it never adds or removes a row, and it never looks at the side or the role", category: "29th")]
	ref array<ref RK29_GearRule> m_aGearRules;

	//------------------------------------------------------------------------------------------------
	override void MergeInto(notnull RK29_KitSetup setup, ResourceName source)
	{
		setup.m_GearLists.AddAll(m_aLists);
		setup.m_AttachmentRules.AddAll(m_aAttachmentRules);
		setup.m_GearRules.AddAll(m_aGearRules);
	}
}

//------------------------------------------------------------------------------------------------
class RK29_IndexedFitRule
{
	string m_sId;
	bool m_bOnlyOnNamed;
	ref array<string> m_aOnlyOn;
	ref array<string> m_aNotOn;

	//------------------------------------------------------------------------------------------------
	bool Allows(notnull RK29_GunNames gun)
	{
		if (m_bOnlyOnNamed && !gun.HasAny(m_aOnlyOn))
			return false;

		return !gun.HasAny(m_aNotOn);
	}
}

//------------------------------------------------------------------------------------------------
class RK29_FitRuleIndex
{
	static const string GROUP = "group.";

	// owns the attachment groups' lists; the map only points at them
	protected ref array<ref RK29_GearList> m_aGroupLists = {};
	protected ref map<string, RK29_GearList> m_mLists = new map<string, RK29_GearList>();
	protected ref array<ref RK29_IndexedFitRule> m_aRules = {};
	protected ref map<string, ref array<RK29_IndexedFitRule>> m_mRulesByGear = new map<string, ref array<RK29_IndexedFitRule>>();
	protected ref map<string, ref array<RK29_IndexedFitRule>> m_mRulesByGarment = new map<string, ref array<RK29_IndexedFitRule>>();

	//------------------------------------------------------------------------------------------------
	void RK29_FitRuleIndex(notnull RK29_KitSetup setup)
	{
		foreach (RK29_GearList list : setup.m_GearLists.m_aAll)
		{
			if (list && !m_mLists.Contains(RK29_GunNames.LIST + list.m_sId))
				m_mLists.Set(RK29_GunNames.LIST + list.m_sId, list);
		}
		foreach (RK29_AttachmentSet given : setup.m_AttachmentSets.m_aAll)
		{
			RK29_GearList members = new RK29_GearList();
			members.m_sId = given.m_sId;
			members.m_aMembers = given.m_aAttachments;
			m_aGroupLists.Insert(members);
			if (!m_mLists.Contains(GROUP + given.m_sId))
				m_mLists.Set(GROUP + given.m_sId, members);
		}
		foreach (RK29_AttachmentRule attachmentRule : setup.m_AttachmentRules.m_aAll)
		{
			if (attachmentRule)
				IndexAttachmentRule(attachmentRule);
		}
		foreach (RK29_GearRule gearRule : setup.m_GearRules.m_aAll)
		{
			if (gearRule)
				IndexGearRule(gearRule);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void IndexAttachmentRule(notnull RK29_AttachmentRule attachmentRule)
	{
		RK29_IndexedFitRule indexed = new RK29_IndexedFitRule();
		indexed.m_sId = attachmentRule.m_sId;
		indexed.m_bOnlyOnNamed = NamesAnything(attachmentRule.m_aOnlyOn);
		indexed.m_aOnlyOn = attachmentRule.m_aOnlyOn;
		indexed.m_aNotOn = attachmentRule.m_aNotOn;
		m_aRules.Insert(indexed);

		array<string> gear = {};
		Expand(attachmentRule.m_aGear, gear);
		FileUnder(gear, indexed, m_mRulesByGear);
	}

	//------------------------------------------------------------------------------------------------
	protected void IndexGearRule(notnull RK29_GearRule gearRule)
	{
		RK29_IndexedFitRule indexed = new RK29_IndexedFitRule();
		indexed.m_sId = gearRule.m_sId;
		indexed.m_bOnlyOnNamed = true;
		indexed.m_aOnlyOn = gearRule.m_aOnlyWith;
		m_aRules.Insert(indexed);
		if (gearRule.m_aGear)
			FileUnder(gearRule.m_aGear, indexed, m_mRulesByGarment);
	}

	//------------------------------------------------------------------------------------------------
	protected void FileUnder(notnull array<string> gear, notnull RK29_IndexedFitRule indexed,
		notnull map<string, ref array<RK29_IndexedFitRule>> into)
	{
		foreach (string gearId : gear)
		{
			array<RK29_IndexedFitRule> rules = into.Get(gearId);
			if (!rules)
			{
				rules = {};
				into.Set(gearId, rules);
			}
			if (!rules.Contains(indexed))
				rules.Insert(indexed);
		}
	}

	//------------------------------------------------------------------------------------------------
	void CollectGarmentRules(notnull RK29_GarmentDef def,
		notnull array<RK29_IndexedFitRule> outRules)
	{
		AppendGarmentRules(def.m_sId, outRules);
		if (def.m_sVersionOf != "")
			AppendGarmentRules(def.m_sVersionOf, outRules);
	}

	//------------------------------------------------------------------------------------------------
	protected void AppendGarmentRules(string garmentId, notnull array<RK29_IndexedFitRule> outRules)
	{
		array<RK29_IndexedFitRule> rules = m_mRulesByGarment.Get(garmentId);
		if (!rules)
			return;

		foreach (RK29_IndexedFitRule indexed : rules)
		{
			if (!outRules.Contains(indexed))
				outRules.Insert(indexed);
		}
	}

	//------------------------------------------------------------------------------------------------
	static bool AllAllow(notnull array<RK29_IndexedFitRule> rules, notnull RK29_GunNames gun)
	{
		foreach (RK29_IndexedFitRule indexed : rules)
		{
			if (!indexed.Allows(gun))
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	static bool NamesAnything(array<string> names)
	{
		if (!names)
			return false;

		foreach (string name : names)
		{
			if (name != "")
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	void Expand(array<string> names, notnull array<string> outIds)
	{
		array<string> visiting = {};
		ExpandInto(names, outIds, visiting);
	}

	//------------------------------------------------------------------------------------------------
	protected void ExpandInto(array<string> names, notnull array<string> outIds,
		notnull array<string> visiting)
	{
		if (!names)
			return;

		foreach (string name : names)
		{
			RK29_GearList list = m_mLists.Get(name);
			if (!list)
			{
				if (name != "" && !outIds.Contains(name))
					outIds.Insert(name);
				continue;
			}
			if (visiting.Contains(name))
				continue;

			visiting.Insert(name);
			ExpandInto(list.m_aMembers, outIds, visiting);
			visiting.RemoveItemOrdered(name);
		}
	}

	//------------------------------------------------------------------------------------------------
	void CollectListsHolding(notnull RK29_GunNames gun, notnull array<string> outLists)
	{
		foreach (string listName, RK29_GearList list : m_mLists)
		{
			array<string> members = {};
			Expand(list.m_aMembers, members);
			if (gun.HasAny(members))
				outLists.Insert(listName);
		}
	}

	//------------------------------------------------------------------------------------------------
	bool IsList(string name)
	{
		return m_mLists.Contains(name);
	}

	//------------------------------------------------------------------------------------------------
	bool ListReachesItself(string listName)
	{
		array<string> seen = {};
		array<string> queue = {listName};
		while (!queue.IsEmpty())
		{
			RK29_GearList list = m_mLists.Get(queue[0]);
			queue.RemoveOrdered(0);
			if (!list || !list.m_aMembers)
				continue;

			foreach (string member : list.m_aMembers)
			{
				if (member == listName)
					return true;
				if (seen.Contains(member))
					continue;
				seen.Insert(member);
				queue.Insert(member);
			}
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	void CollectLimitedGear(notnull array<string> outIds)
	{
		foreach (string gearId, array<RK29_IndexedFitRule> rules : m_mRulesByGear)
		{
			outIds.Insert(gearId);
		}
	}

	//------------------------------------------------------------------------------------------------
	string RefusingRule(notnull RK29_AttachmentDef def, RK29_GunNames gun)
	{
		if (!gun)
			return "";

		RK29_IndexedFitRule refusing = FirstRefusing(def.m_sId, gun);
		if (!refusing && def.m_sVersionOf != "")
			refusing = FirstRefusing(def.m_sVersionOf, gun);
		if (!refusing)
			return "";

		return refusing.m_sId;
	}

	//------------------------------------------------------------------------------------------------
	void CollectRefusingRules(notnull RK29_AttachmentDef def, RK29_GunNames gun,
		notnull array<string> outRules)
	{
		if (!gun)
			return;

		CollectRefusingFor(def.m_sId, gun, outRules);
		if (def.m_sVersionOf != "")
			CollectRefusingFor(def.m_sVersionOf, gun, outRules);
	}

	//------------------------------------------------------------------------------------------------
	protected RK29_IndexedFitRule FirstRefusing(string gearId, notnull RK29_GunNames gun)
	{
		array<RK29_IndexedFitRule> rules = m_mRulesByGear.Get(gearId);
		if (!rules)
			return null;

		foreach (RK29_IndexedFitRule indexed : rules)
		{
			if (!indexed.Allows(gun))
				return indexed;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected void CollectRefusingFor(string gearId, notnull RK29_GunNames gun,
		notnull array<string> outRules)
	{
		array<RK29_IndexedFitRule> rules = m_mRulesByGear.Get(gearId);
		if (!rules)
			return;

		foreach (RK29_IndexedFitRule indexed : rules)
		{
			if (!indexed.Allows(gun) && !outRules.Contains(indexed.m_sId))
				outRules.Insert(indexed.m_sId);
		}
	}
}
