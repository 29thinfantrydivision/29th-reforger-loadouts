//------------------------------------------------------------------------------------------------
//! What a kit changes in the shared lists it offers, and the exclusions one pick puts on another.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
//! "tow_items/pod: default 6, max 6". Names only the numbers that form of target reads, as
//! RK29_OverrideVerbs.ApplyAdjust does.
class RK29_OverrideAdjustTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		// each starts at the attribute's default: Get may leave it alone where the conf does not state it
		string target = "";
		source.Get("m_sTarget", target);
		if (target == "")
			target = "(no target)";

		array<string> changes = {};
		if (target.IndexOf("/") >= 0)
		{
			AppendChange(source, "m_iMin", "min", changes);
			AppendChange(source, "m_iDefault", "default", changes);
			AppendChange(source, "m_iMax", "max", changes);
		}
		else
		{
			AppendChange(source, "m_iBudget", "budget", changes);
		}

		title = target;
		if (changes.IsEmpty())
		{
			title += ": no change";
			return true;
		}

		foreach (int i, string change : changes)
		{
			if (i == 0)
				title += ": ";
			else
				title += ", ";
			title += change;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void AppendChange(BaseContainer source, string field, string label,
		notnull array<string> outChanges)
	{
		int value = -1;
		source.Get(field, value);
		if (value >= 0)
			outChanges.Insert(label + " " + value.ToString());
	}
}

//------------------------------------------------------------------------------------------------
//! -1 keeps a number. A "group" target reads only the budget, a "group/entry" one only the bounds.
[BaseContainerProps(), RK29_OverrideAdjustTitle()]
class RK29_OverrideAdjust
{
	[Attribute(desc: "What this adjusts, in three forms. \"group\" - the group of that id, whichever weapon offers it. \"weapon:group\" - only the group that comes with that gun, named by its id (m21:battle_rifle_ammo), a type or tag (tag.battle_rifle:battle_rifle_ammo) or a gun list of RK29_FitRules.conf (list.low_sights_blocked:rifle_ammo). \"group/entry\" or \"weapon:group/entry\" - one entry within it. The weapon axis is ':', the entry axis is '/'. Amounts only: attachment lists and gear set variants have none, and are changed in m_aContents", category: "29th")]
	string m_sTarget;

	[Attribute("-1", desc: "ENTRY targets: new min for the entry (-1 = keep)", category: "29th")]
	int m_iMin;

	[Attribute("-1", desc: "ENTRY targets: new default count for the entry (-1 = keep)", category: "29th")]
	int m_iDefault;

	[Attribute("-1", desc: "ENTRY targets: new max for the entry (-1 = keep). Never 0: to take an entry away, use m_aContents", category: "29th")]
	int m_iMax;

	[Attribute("-1", desc: "GROUP targets: new budget for a BUDGETED group (-1 = keep)", category: "29th")]
	int m_iBudget;
}

//------------------------------------------------------------------------------------------------
class RK29_OverrideSubstituteTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		string target = "";
		source.Get("m_sTarget", target);
		if (target == "")
			target = "(no target)";

		string replaceWith = "";
		source.Get("m_sReplaceWith", replaceWith);
		if (replaceWith == "")
			title = target + " -> (removed)";
		else
			title = target + " -> " + replaceWith;
		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! Swaps one group for another when the groups are built, not with m_aAdjust: the new group still has to be
//! pruned to what the gun can mount.
[BaseContainerProps(), RK29_OverrideSubstituteTitle()]
class RK29_OverrideSubstitute
{
	[Attribute(desc: "Which group reference to swap, addressed exactly as an adjustment is: \"group\" for that id whichever weapon offers it, \"weapon:group\" for the one that comes with that gun, named by its id (m21:optics), a type or tag (tag.battle_rifle:optics) or a gun list (list.low_sights_blocked:optics). An entry axis is meaningless here - a substitution swaps whole groups", category: "29th")]
	string m_sTarget;

	[Attribute(desc: "Catalog group id to offer instead. EMPTY REMOVES the group outright, which is how a kit says 'this weapon keeps the sight it comes with' - and it is legal authoring, not an omission", category: "29th")]
	string m_sReplaceWith;
}

//------------------------------------------------------------------------------------------------
class RK29_OverrideContentsTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		string target = "";
		source.Get("m_sGroup", target);
		if (target == "")
			target = "(no target)";

		array<string> removed = {};
		source.Get("m_aRemove", removed);
		array<string> added = {};
		source.Get("m_aAdd", added);

		title = target;
		if (!removed.IsEmpty())
			title += ", without " + SCR_StringHelper.Join(", ", removed);
		if (!added.IsEmpty())
			title += ", with " + SCR_StringHelper.Join(", ", added);

		array<string> starts = {};
		source.Get("m_aDefaultList", starts);
		if (!starts.IsEmpty())
			title += ", starts on " + SCR_StringHelper.Join(", ", starts);
		return true;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), RK29_OverrideContentsTitle()]
class RK29_OverrideContents
{
	[Attribute(desc: "The list this changes, by its id, e.g. medical. A clothing slot goes by its name, e.g. Back. An attachment list, e.g. optics, is changed on every gun that has it, or on some with the gun in front: its id (m4a1:optics), a type or tag (tag.battle_rifle:optics) or a gun list (list.low_sights_blocked:optics). A gear set's variants go by the set, e.g. tow_variant. Not a gun's ammo, which its magazine groups decide, and not the other lists a gear set brings. Naming a list merged into a wider one removes only from what it contributed", category: "29th")]
	string m_sGroup;

	[Attribute(desc: "Entry ids to take out, before anything is added. \"none\" makes the list one that must be answered. The part a gun comes with cannot be taken out. If the kit started on it, the next entry the list names in m_aDefaultList takes over, unless this says otherwise", category: "29th")]
	ref array<string> m_aRemove;

	[Attribute(desc: "What to put in: \"list\" for everything in a catalog list, \"list/entry\" for one entry of it, or \"none\" to let the list go unanswered. Not for attachment lists: those are filled from the groups the side's roster names. A list's own None never comes along. Nothing added becomes what the kit starts on - say that with m_aDefaultList - but in a list of amounts each added entry starts at its own count", category: "29th")]
	ref array<string> m_aAdd;

	[Attribute(desc: "Entry ids the kit should start on, best first, \"none\" included. They go ahead of the ones the list names itself; the first one the kit has wins, so a shared override can name one per side. On a gun's attachments, the first one the gun can take. Leave empty to keep the start as it is", category: "29th")]
	ref array<string> m_aDefaultList;
}

//------------------------------------------------------------------------------------------------
class RK29_ExclusionTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		string when;
		source.Get("m_sWhen", when);
		int moreThan;
		source.Get("m_iMoreThan", moreThan);
		if (moreThan > 0)
			when = string.Format("more than %1 %2", moreThan, when);

		array<string> named = {};
		source.Get("m_aAllowOnly", named);
		if (!named.IsEmpty())
		{
			title = when + " allows only " + SCR_StringHelper.Join(", ", named);
			return true;
		}

		source.Get("m_aBlock", named);
		title = when + " blocks " + SCR_StringHelper.Join(", ", named);
		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! One pick ruling out another by kit doctrine; what cannot physically fit is read off the prefabs. Array
//! order is priority: of two that block each other, the later never fires. Do not add a "requires": blocking
//! on one would make the order of picks matter.
[BaseContainerProps(), RK29_ExclusionTitle()]
class RK29_Exclusion
{
	[Attribute(desc: "The pick to watch: \"list/entry\", e.g. grenades/frag, or \"list\" for anything in it. \"list/none\" watches for nothing being picked there. A garment type works as a list. A list a gun brings goes behind the gun's name, e.g. m21:optics", category: "29th")]
	string m_sWhen;

	[Attribute("0", desc: "Only when the kit has more than this many of it, e.g. 4. 0 = as soon as it has one", params: "0 inf", category: "29th")]
	int m_iMoreThan;

	[Attribute(desc: "What the player can then not take, each written like m_sWhen. \"list\" blocks everything in it but still lets it be left empty; \"list/none\" means something has to be picked there. Fill in this or m_aAllowOnly, not both", category: "29th")]
	ref array<string> m_aBlock;

	[Attribute(desc: "The other way round: of each list named here, only what is named can still be taken. Name a list more than once to keep several things, and \"list/none\" if it may be left empty. Lists not named here are left alone", category: "29th")]
	ref array<string> m_aAllowOnly;

	//------------------------------------------------------------------------------------------------
	bool IsAllowOnly()
	{
		return m_aAllowOnly && !m_aAllowOnly.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	array<string> Named()
	{
		if (IsAllowOnly())
			return m_aAllowOnly;
		if (m_aBlock)
			return m_aBlock;
		return {};
	}
}

//------------------------------------------------------------------------------------------------
//! Abstract: author RK29_Override or RK29_OverrideRef.
[BaseContainerProps(insertable: false)]
class RK29_OverrideStep
{
}

//------------------------------------------------------------------------------------------------
//! Applied in list order, inline steps and references alike, and the later wins. Substitutions run before the
//! offer is pruned to what each gun can mount, adjustments after it.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_Override : RK29_OverrideStep
{
	[Attribute(desc: "Name for this step, saying why it is there. Required where it has m_aContents. On a side's override it is also what a kit writes in m_aSideOptOuts to go without it", category: "29th")]
	string m_sId;

	[Attribute(desc: "Group swaps - a weapon draws from a different group, or from none. Applied at group-build time, BEFORE the capability prune, so the replacement is screened against the owning weapon like any other offer", category: "29th")]
	ref array<ref RK29_OverrideSubstitute> m_aSubstitute;

	[Attribute(desc: "What a list holds and starts on: entries taken out or put in, and the start. Runs before m_aAdjust whatever the step order, so an adjustment may name an entry added here", category: "29th")]
	ref array<ref RK29_OverrideContents> m_aContents;

	[Attribute(desc: "Targeted bound/default changes", category: "29th")]
	ref array<ref RK29_OverrideAdjust> m_aAdjust;

	[Attribute(desc: "Catalog choice groups this override ADDS to the kit's offer, by id - after the groups the composition states, same catalog lookup, same substitution grammar, and a duplicate id keeps the first appearance", category: "29th")]
	ref array<string> m_aAddGroups;

	//------------------------------------------------------------------------------------------------
	string Id()
	{
		return m_sId;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sOverride")]
class RK29_OverrideRef : RK29_OverrideStep
{
	[Attribute(desc: "Id of an override in an override catalog", category: "29th")]
	string m_sOverride;
}

//------------------------------------------------------------------------------------------------
//! Two overrides sharing an m_sId make every reference to it ambiguous.
[BaseContainerProps(configRoot: true)]
class RK29_OverrideCatalog : RK29_Catalog
{
	[Attribute(desc: "Override steps any kit may name with an RK29_OverrideRef in its m_aOverrides", category: "29th")]
	ref array<ref RK29_Override> m_aOverrides;

	//------------------------------------------------------------------------------------------------
	override void MergeInto(notnull RK29_KitSetup setup, ResourceName source)
	{
		setup.m_Overrides.AddAll(m_aOverrides);
	}
}
