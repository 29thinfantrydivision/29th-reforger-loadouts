//------------------------------------------------------------------------------------------------
//! Override: the four verbs a kit uses to bend a shared offer to its own doctrine - substitute a
//! group, change what one holds, adjust its numbers, add another - plus the exclusions one choice
//! imposes on another.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
//! Title for an adjustment: its target and what it changes - "tow_items/pod: default 6, max 6",
//! "m252_shells: budget 30" - so a list of them reads as a summary.
//! Only the numbers the path form reads are named, matching RK29_KitResolve.ApplyAdjust.
class RK29_OverrideAdjustTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		// every local starts at the attribute's own default, so an unset field reads the same
		// whether Get fills in the default or leaves the local alone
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

			bool isDefault = false;
			if (source.Get("m_bDefault", isDefault) && isDefault)
				changes.Insert("default pick");
		}
		else
		{
			AppendChange(source, "m_iBudget", "budget", changes);
			AppendChange(source, "m_iBudgetMin", "budget min", changes);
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
//! One targeted change to a group or entry a kit offers. -1 = leave that bound alone. The path
//! decides which fields do anything: bare "group" reads only the two budget numbers,
//! "group/entry" only bounds.
[BaseContainerProps(), RK29_OverrideAdjustTitle()]
class RK29_OverrideAdjust
{
	[Attribute(desc: "What this adjusts, in three forms. \"group\" - the group of that id, whichever weapon offers it, and the only form there was: every target authored before the weapon axis still means exactly what it always did. \"weapon:group\" - only the group owned by THAT catalog weapon id, which is how a kit carrying two optic-capable guns speaks to one of them. \"group/entry\" or \"weapon:group/entry\" - one entry within it. The weapon axis is ':', the entry axis is '/'", category: "29th")]
	string m_sTarget;

	[Attribute("-1", desc: "ENTRY targets: new min for the entry (-1 = keep)", category: "29th")]
	int m_iMin;

	[Attribute("-1", desc: "ENTRY targets: new default count for the entry (-1 = keep)", category: "29th")]
	int m_iDefault;

	[Attribute("-1", desc: "ENTRY targets: new max for the entry (-1 = keep). Never 0: to take an entry away, use m_aContents", category: "29th")]
	int m_iMax;

	[Attribute("0", desc: "ENTRY targets: make THIS entry the start, in a list that comes with a gun or a gear set: a gun's sight, the round it is loaded with, \"tow_variant/assistant\". \"group/none\" starts on None, where the list allows it. For one of the kit's own lists use m_aStartsOn in m_aContents", category: "29th")]
	bool m_bDefault;

	[Attribute("-1", desc: "GROUP targets: new budget for a BUDGETED group (-1 = keep)", category: "29th")]
	int m_iBudget;

	[Attribute("-1", desc: "GROUP targets: new spend floor for a BUDGETED group (-1 = keep, 0 = no floor). Clamped to the budget this kit ends up with", category: "29th")]
	int m_iBudgetMin;
}

//------------------------------------------------------------------------------------------------
class RK29_OverrideSubstituteTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		// Get leaves the out-param untouched when the conf never authored the attribute, so
		// "absent" has to be a value already held here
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
//! One group a kit offers something else in place of - "let this weapon have 4x and that one not",
//! which the numeric adjustments cannot say.
//!
//! Runs at group-build time, not with the adjustments: the replacement must be capability-pruned
//! against the owning weapon, and pruning is over by the time the numbers are applied. See
//! RK29_KitResolve.BuildOffer for the order. Substituting in a group flagged m_bMagnifiedExempt is
//! also how a kit gets glass that neither badges nor counts toward the squad tally.
[BaseContainerProps(), RK29_OverrideSubstituteTitle()]
class RK29_OverrideSubstitute
{
	[Attribute(desc: "Which group reference to swap, addressed exactly as an adjustment is: \"group\" for that id whichever weapon offers it, \"weapon:group\" for the one owned by that catalog weapon id. An entry axis is meaningless here - a substitution swaps whole groups", category: "29th")]
	string m_sTarget;

	[Attribute(desc: "Catalog group id to offer instead. EMPTY REMOVES the group outright, which is how a kit says 'this weapon takes irons' - and it is legal authoring, not an omission", category: "29th")]
	string m_sReplaceWith;
}

//------------------------------------------------------------------------------------------------
class RK29_OverrideContentsTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		string slot = "";
		source.Get("m_sSlot", slot);
		string target = "";
		source.Get("m_sGroup", target);
		if (slot != "")
			target = slot + " slot";
		if (target == "")
			target = "(no target)";

		bool removeAll = false;
		if (source.Get("m_bRemoveAll", removeAll) && removeAll)
		{
			title = target + ": removed";
			return true;
		}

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
		source.Get("m_aStartsOn", starts);
		if (!starts.IsEmpty())
			title += ", starts on " + SCR_StringHelper.Join(", ", starts);
		return true;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), RK29_OverrideContentsTitle()]
class RK29_OverrideContents
{
	[Attribute(desc: "The worn slot whose list this changes - Hat, Back, HandWear - whatever that list is called in this kit. Fill this or m_sGroup, never both", category: "29th")]
	string m_sSlot;

	[Attribute(desc: "Id of the list this changes, for a list that is not worn. Only the kit's own lists: not a gun's ammo or attachments, not what a gear set brings. Naming a list merged into a wider one removes only from what it contributed", category: "29th")]
	string m_sGroup;

	[Attribute(desc: "Entry ids to take out, before anything is added. \"none\" makes the list one that must be answered. If the kit started on it, the next entry the list names in m_aStartsOn takes over, unless this says otherwise", category: "29th")]
	ref array<string> m_aRemove;

	[Attribute(desc: "What to put in: \"list\" for everything in a catalog list, \"list/entry\" for one entry of it, or \"none\" to let the list go unanswered. A list's own None never comes along. Nothing added becomes what the kit starts on - say that with m_aStartsOn - but in a list of amounts each added entry starts at its own count", category: "29th")]
	ref array<string> m_aAdd;

	[Attribute(desc: "Entry ids the kit should start on, best first, \"none\" included. They go ahead of the ones the list names itself; the first one the kit has wins, so a shared override can name one per side. Leave empty to keep the start as it is", category: "29th")]
	ref array<string> m_aStartsOn;

	[Attribute("0", desc: "Take the whole list away. On a worn slot the slot stays empty", category: "29th")]
	bool m_bRemoveAll;
}

//------------------------------------------------------------------------------------------------
class RK29_ExclusionTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		string when = "";
		source.Get("m_sWhen", when);
		array<string> allowed = {};
		source.Get("m_aAllowOnly", allowed);
		if (!allowed.IsEmpty())
		{
			title = when + " allows only " + SCR_StringHelper.Join(", ", allowed);
			return true;
		}

		string blocked = "";
		source.Get("m_sBlock", blocked);
		title = when + " blocks " + blocked;
		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! One choice ruling out another - kit doctrine, not physics (physics is read off the prefabs by
//! the attachment legality pass).
//!
//! A blocked entry counts as zero, which stops two exclusions feeding each other: once one fires its
//! target can no longer satisfy anything. Exclusions run in array order, so where two could each rule
//! out the other, the earlier wins and the later never fires.
//!
//! Do not add a "requires": a requirement that blocks makes kit-building order-dependent (take the
//! mine before the detonator and the mine is dead). If ever wanted, it must warn, not forbid.
[BaseContainerProps(), RK29_ExclusionTitle()]
class RK29_Exclusion
{
	[Attribute(desc: "What to look at: \"group/entry\", weapon-qualified as \"m16a3:optics/4x20\" where the group belongs to a gun. Naming a group without an entry counts everything in it; naming a group merged into a wider one through m_aIncludeGroups counts only what that group contributed. The reserved entry \"group/none\" watches for the group ANSWERING None - the bare seat, the empty weapon slot - which is how a rule keys on what the player did not take", category: "29th")]
	string m_sWhen;

	[Attribute("0", desc: "Fires when the count above EXCEEDS this. 0 = picked at all, which is the usual case; a number expresses \"more than four frags\" without a second kind of condition", category: "29th")]
	int m_iOver;

	[Attribute(desc: "What that rules out: \"group/entry\" for one option, or a bare \"group\" to rule out all of it. A group merged into a wider one through m_aIncludeGroups rules out only what it contributed - how a whole family is blocked without listing it, so a later addition to the family is covered. Same weapon-qualified form. The reserved entry \"group/none\" WITHHOLDS the bare answer, so a slot that may be left empty by some kits must be filled in this one; a bare \"group\" never takes None away, which is what makes FORCING None spellable as blocking everything else", category: "29th")]
	string m_sBlock;

	[Attribute(desc: "Use instead of m_sBlock to say what is LEFT: every list named here keeps only what is named, None included. \"list\" keeps all its entries but not None, \"list/entry\" keeps one, \"list/none\" keeps None; name a list more than once to keep several things. Whatever is added to those lists later is ruled out until it is named here. Lists not named are left alone", category: "29th")]
	ref array<string> m_aAllowOnly;
}

//------------------------------------------------------------------------------------------------
//! One element of a composition's override list: the override itself written inline, or a reference to
//! one in a catalog. Abstract - author RK29_Override or RK29_OverrideRef.
[BaseContainerProps(insertable: false)]
class RK29_OverrideStep
{
}

//------------------------------------------------------------------------------------------------
//! One doctrine step over the groups a kit offers. Applied in list order, later wins - and the list
//! is one list, so an inline step and a reference are ordered against each other by where they were
//! authored, not by which kind they are.
//!
//! The two verb sets do not run at the same moment: substitutions decide which group a reference
//! resolves to and run before capability pruning, adjustments change numbers in groups that already
//! exist and run after. Both still read in step order, so a later step's substitution loses to an
//! earlier one over the same reference - first-wins.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_Override : RK29_OverrideStep
{
	[Attribute(desc: "Name for this step, saying why it is there. Required where it has m_aContents. On a side's override it is also what a kit writes in m_aSideOptOuts to go without it", category: "29th")]
	string m_sId;

	[Attribute(desc: "Group swaps - a weapon draws from a different group, or from none. Applied at group-build time, BEFORE the capability prune, so the replacement is screened against the owning weapon like any other offer", category: "29th")]
	ref array<ref RK29_OverrideSubstitute> m_aSubstitute;

	[Attribute(desc: "What one of the kit's own lists holds: entries taken out or put in. Runs before m_aAdjust whatever the step order, so an adjustment may name an entry added here", category: "29th")]
	ref array<ref RK29_OverrideContents> m_aContents;

	[Attribute(desc: "Targeted bound/default changes", category: "29th")]
	ref array<ref RK29_OverrideAdjust> m_aAdjust;

	[Attribute(desc: "Catalog choice groups this override ADDS to the kit's offer, by id - after the groups the composition states, same catalog lookup, same substitution grammar, and a duplicate id keeps the first appearance", category: "29th")]
	ref array<string> m_aAddGroups;
}

//------------------------------------------------------------------------------------------------
//! An override taken by name from a catalog, standing in the kit's list exactly where an inline step
//! would - so which of the two runs first is where they sit in that list.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sOverride")]
class RK29_OverrideRef : RK29_OverrideStep
{
	[Attribute(desc: "Id of an override in an override catalog", category: "29th")]
	string m_sOverride;
}

//------------------------------------------------------------------------------------------------
//! Override catalog - Configs/KitSystem/Catalogs/*.conf. Override steps a kit can name instead of
//! copying. Referenced by ID: two library overrides sharing an m_sId make every reference ambiguous.
[BaseContainerProps(configRoot: true)]
class RK29_OverrideCatalog
{
	[Attribute(desc: "Override steps any kit may name with an RK29_OverrideRef in its m_aOverrides", category: "29th")]
	ref array<ref RK29_Override> m_aOverrides;
}
