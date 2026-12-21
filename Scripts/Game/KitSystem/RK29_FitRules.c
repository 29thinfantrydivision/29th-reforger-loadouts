//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_GearList
{
	[Attribute(desc: "Name the rules and other lists use for this list. Say what the gear IS, never which side carries it: front_sight_post, low_mount_sights", category: "29th")]
	string m_sId;

	[Attribute(desc: "Gun ids or attachment ids, never both, and names of other lists of the same kind. A gun or attachment named here covers its versions (the weapon and attachment versions files); a version named here covers only itself. A gun that is its own definition rather than a version - a grenade launcher model, a suppressed model - is named on its own", category: "29th")]
	ref array<string> m_aMembers;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_AttachmentRule
{
	[Attribute(desc: "The reason, as a name: mdo_is_the_m240s", category: "29th")]
	string m_sId;

	[Attribute(desc: "Attachment ids or attachment list names this rule limits", category: "29th")]
	ref array<string> m_aGear;

	[Attribute(desc: "Gun ids or gun list names: the gear is offered on these guns and no others. Empty = no such limit; a name that turns out to hold no gun keeps the gear off every gun. A gun missing from here loses the gear, which shows in the picker", category: "29th")]
	ref array<string> m_aOnlyOn;

	[Attribute(desc: "Gun ids or gun list names: the gear is never offered on these guns. A gun missing from here keeps the gear, and nothing says so", category: "29th")]
	ref array<string> m_aNotOn;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_GearRule
{
	[Attribute(desc: "The reason, as a name: mg_harness_is_for_belt_feds", category: "29th")]
	string m_sId;

	[Attribute(desc: "Garment ids this rule limits, from the garment catalog. A garment named here covers its versions", category: "29th")]
	ref array<string> m_aGear;

	[Attribute(desc: "Gun ids or gun list names: the garment can be worn with these guns and no others. A gun named here covers its versions. Taking no gun at all from the list these guns are in leaves the garment free. A gun missing from here greys the garment out, which shows in the picker", category: "29th")]
	ref array<string> m_aOnlyWith;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class RK29_FitRuleCatalog
{
	[Attribute(desc: "Named lists of guns or of attachments, for the rules", category: "29th")]
	ref array<ref RK29_GearList> m_aLists;

	[Attribute(desc: "Which attachments a gun may take, beyond what it can physically seat. Clothes have their own list, m_aGearRules. Every rule naming an attachment must allow the gun. Rules only take rows away from what a gun's lists offer, never add any, and they never look at the side or the role carrying the gun - a balance limit belongs in the kit's overrides", category: "29th")]
	ref array<ref RK29_AttachmentRule> m_aAttachmentRules;

	[Attribute(desc: "Which clothes can only be worn with certain guns, on every kit of every side. Every rule naming a garment must allow the gun. A rule greys the garment out in the picker, it never adds or removes a row, and it never looks at the side or the role", category: "29th")]
	ref array<ref RK29_GearRule> m_aGearRules;
}

//------------------------------------------------------------------------------------------------
class RK29_IndexedFitRule
{
	string m_sId;
	bool m_bOnlyOnNamed;
	ref array<string> m_aOnlyOn = {};
	ref array<string> m_aNotOn = {};

	//------------------------------------------------------------------------------------------------
	bool Allows(string weaponId, string weaponVersionOf)
	{
		if (m_bOnlyOnNamed && !IsGunIn(m_aOnlyOn, weaponId, weaponVersionOf))
			return false;

		return !IsGunIn(m_aNotOn, weaponId, weaponVersionOf);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsGunIn(notnull array<string> guns, string weaponId, string weaponVersionOf)
	{
		return guns.Contains(weaponId) || (weaponVersionOf != "" && guns.Contains(weaponVersionOf));
	}
}

//------------------------------------------------------------------------------------------------
class RK29_FitRuleIndex
{
	protected ref map<string, RK29_GearList> m_mLists = new map<string, RK29_GearList>();
	protected ref array<ref RK29_IndexedFitRule> m_aRules = {};
	protected ref map<string, ref array<RK29_IndexedFitRule>> m_mRulesByGear = new map<string, ref array<RK29_IndexedFitRule>>();
	protected ref map<string, ref array<RK29_IndexedFitRule>> m_mRulesByGarment = new map<string, ref array<RK29_IndexedFitRule>>();

	//------------------------------------------------------------------------------------------------
	void RK29_FitRuleIndex(notnull RK29_KitSetup setup)
	{
		if (setup.m_aGearLists)
		{
			foreach (RK29_GearList list : setup.m_aGearLists)
			{
				if (list && !m_mLists.Contains(list.m_sId))
					m_mLists.Set(list.m_sId, list);
			}
		}
		if (setup.m_aAttachmentRules)
		{
			foreach (RK29_AttachmentRule attachmentRule : setup.m_aAttachmentRules)
			{
				if (attachmentRule)
					IndexAttachmentRule(attachmentRule);
			}
		}
		if (setup.m_aGearRules)
		{
			foreach (RK29_GearRule gearRule : setup.m_aGearRules)
			{
				if (gearRule)
					IndexGearRule(gearRule);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void IndexAttachmentRule(notnull RK29_AttachmentRule attachmentRule)
	{
		RK29_IndexedFitRule indexed = new RK29_IndexedFitRule();
		indexed.m_sId = attachmentRule.m_sId;
		indexed.m_bOnlyOnNamed = NamesAnything(attachmentRule.m_aOnlyOn);
		Expand(attachmentRule.m_aOnlyOn, indexed.m_aOnlyOn);
		Expand(attachmentRule.m_aNotOn, indexed.m_aNotOn);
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
		Expand(gearRule.m_aOnlyWith, indexed.m_aOnlyOn);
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
	static bool AllAllow(notnull array<RK29_IndexedFitRule> rules, string weaponId,
		string weaponVersionOf)
	{
		foreach (RK29_IndexedFitRule indexed : rules)
		{
			if (!indexed.Allows(weaponId, weaponVersionOf))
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
	bool ListReachesItself(string listId)
	{
		array<string> seen = {};
		array<string> queue = {listId};
		while (!queue.IsEmpty())
		{
			RK29_GearList list = m_mLists.Get(queue[0]);
			queue.RemoveOrdered(0);
			if (!list || !list.m_aMembers)
				continue;

			foreach (string member : list.m_aMembers)
			{
				if (member == listId)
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
	string RefusingRule(notnull RK29_AttachmentDef def, string weaponId, string weaponVersionOf)
	{
		if (weaponId == "")
			return "";

		RK29_IndexedFitRule refusing = FirstRefusing(def.m_sId, weaponId, weaponVersionOf);
		if (!refusing && def.m_sVersionOf != "")
			refusing = FirstRefusing(def.m_sVersionOf, weaponId, weaponVersionOf);
		if (!refusing)
			return "";

		return refusing.m_sId;
	}

	//------------------------------------------------------------------------------------------------
	void CollectRefusingRules(notnull RK29_AttachmentDef def, string weaponId, string weaponVersionOf,
		notnull array<string> outRules)
	{
		if (weaponId == "")
			return;

		CollectRefusingFor(def.m_sId, weaponId, weaponVersionOf, outRules);
		if (def.m_sVersionOf != "")
			CollectRefusingFor(def.m_sVersionOf, weaponId, weaponVersionOf, outRules);
	}

	//------------------------------------------------------------------------------------------------
	protected RK29_IndexedFitRule FirstRefusing(string gearId, string weaponId, string weaponVersionOf)
	{
		array<RK29_IndexedFitRule> rules = m_mRulesByGear.Get(gearId);
		if (!rules)
			return null;

		foreach (RK29_IndexedFitRule indexed : rules)
		{
			if (!indexed.Allows(weaponId, weaponVersionOf))
				return indexed;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected void CollectRefusingFor(string gearId, string weaponId, string weaponVersionOf,
		notnull array<string> outRules)
	{
		array<RK29_IndexedFitRule> rules = m_mRulesByGear.Get(gearId);
		if (!rules)
			return;

		foreach (RK29_IndexedFitRule indexed : rules)
		{
			if (!indexed.Allows(weaponId, weaponVersionOf) && !outRules.Contains(indexed.m_sId))
				outRules.Insert(indexed.m_sId);
		}
	}
}
