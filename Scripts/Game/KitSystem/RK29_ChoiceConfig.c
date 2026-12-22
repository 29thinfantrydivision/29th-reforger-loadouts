//------------------------------------------------------------------------------------------------
//! The choice model: groups and entries live flat in catalogs, referenced by id from compositions
//! and weapon definitions. Per-kit variance never edits a shared definition - it goes through
//! RK29_Override. A group declares its kind by its class; RK29_GroupResolver.ResolveGroup reads that
//! once and downstream reads the marker it leaves, never the entries that survived filtering.
//! Addressing is "group" / "group/entry", the same spelling in overrides, wire and validator output.
//------------------------------------------------------------------------------------------------

//! How a group constrains what may be taken from it.
enum RK29_EChoiceKind
{
	//! Pick exactly one entry (an attachment point, the weapon of a slot).
	EXCLUSIVE = 0,
	//! Per-entry counts within each entry's min/max (ammo).
	COUNTED = 1,
	//! Per-entry counts, and the cost-weighted sum must fit m_iBudget (mines and demo).
	BUDGETED = 2,
}

//------------------------------------------------------------------------------------------------
//! How a list is put in order for the player. Donor rows are last in every one of these, and rows
//! that tie keep their written order.
enum RK29_ESort
{
	AS_WRITTEN,
	NAME,
	//! Storage of the item's own prefab, smallest first.
	STORAGE,
	//! Highest magnification, lowest first.
	ZOOM,
	//! RK29_EGunType, badge guns after the others, then name.
	GUN_TYPE,
}

//------------------------------------------------------------------------------------------------
class RK29_ChoiceEntryTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		title = PayloadTitle(source);

		bool donorOnly;
		if (source.Get("m_bDonorOnly", donorOnly) && donorOnly)
			title = "(donor) " + title;

		// Get leaves the local alone when the conf never mentions the flag - default must be true
		bool enabled = true;
		if (source.Get("m_bEnabled", enabled) && !enabled)
			title = "(parked) " + title;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected string PayloadTitle(BaseContainer source)
	{
		string id;
		source.Get("m_sId", id);
		if (id != "")
			return id;

		// most specific first
		string s;
		if (source.Get("m_sAttachment", s) && s != "")
			return s;
		if (source.Get("m_sGarment", s) && s != "")
			return s;
		if (source.Get("m_sAlias", s) && s != "")
			return s;

		ResourceName rn;
		if (source.Get("m_sPrefab", rn) && rn != ResourceName.Empty)
			return FilePath.StripPath(rn);

		return "(empty)";
	}
}

//------------------------------------------------------------------------------------------------
//! What every choice shares. Quantities belong to countable payloads only, so an attachment entry
//! never shows dead count fields.
[BaseContainerProps(), RK29_ChoiceEntryTitle()]
class RK29_ChoiceEntryBase
{
	[Attribute(desc: "Id overrides and the wire address this entry by (\"group/entry\"). Empty = derived from the payload - an item stating BOTH a prefab and an alias is addressed by the ALIAS while the prefab still supplies what is issued - fine until an override needs to name it", category: "29th")]
	string m_sId;

	[Attribute(desc: "Picker label override. Empty = the resolved item's own display name", category: "29th")]
	string m_sDisplayName;

	[Attribute(desc: "Offer this entry only to the factions named (e.g. US) - how a shared role authors several factions' choices in one group. EMPTY = every faction. A LIST rather than one key so an entry two factions share is written once instead of copied per faction and left to drift; a default flag per faction is fine, filtering runs first", category: "29th")]
	ref array<string> m_aFactionKeys;

	// Dropped exactly where a wrong-faction entry is, before anything downstream can see it.
	[Attribute("1", desc: "Offer this entry. Clear it to PARK the entry - it stays authored, with its numbers and its id, but resolves as if absent. For shelving content (a future weapon, an ammo type) without deleting the authoring", category: "29th")]
	bool m_bEnabled;

	// Anyone may still take the entry: nothing reads this but the menu and
	// RK29_ResolvedGroup.PutDonorsLast. Read off m_Def by RK29_MenuRowKit.IsDonorOnly.
	[Attribute("0", desc: "Mark this entry Donor Only in the picker: a green bar at the right end of its row, and of the tile summarising it while it is the standing pick. DISPLAY ONLY - nothing stops a non-donor taking it; the unit polices that", category: "29th")]
	bool m_bDonorOnly;

	[Attribute(desc: "Tags this row has on top of its gun's, sight's or item's, names from RK29_Tags.conf - for what only the row says, such as a round the row names by prefab. A script can take tagged gear away from a side and a role. A donor row has donor already", category: "29th")]
	ref array<string> m_aTags;

	//------------------------------------------------------------------------------------------------
	//! What overrides, picks and the wire call this row.
	string Id()
	{
		if (m_sId != "")
			return m_sId;
		return PayloadId();
	}

	//------------------------------------------------------------------------------------------------
	protected string PayloadId()
	{
		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! The catalog gear this row hands out, null for a row that names none.
	RK29_GearDef Gear(notnull RK29_KitSetup setup)
	{
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! What the row issues to this faction, empty where nothing states it.
	ResourceName PrefabFor(notnull RK29_KitSetup setup, string factionKey)
	{
		RK29_GearDef gear = Gear(setup);
		if (!gear)
			return ResourceName.Empty;
		return gear.Prefab();
	}

	//------------------------------------------------------------------------------------------------
	//! An empty list is everybody, not nobody.
	bool ServesFaction(string factionKey)
	{
		return !m_aFactionKeys || m_aFactionKeys.IsEmpty() || m_aFactionKeys.Contains(factionKey);
	}

	//------------------------------------------------------------------------------------------------
	//! Whether both rows could reach the same kit, which tells a real duplicate from a pair for two sides.
	bool SharesFaction(notnull RK29_ChoiceEntryBase other)
	{
		if (!m_aFactionKeys || m_aFactionKeys.IsEmpty() || !other.m_aFactionKeys || other.m_aFactionKeys.IsEmpty())
			return true;

		foreach (string key : m_aFactionKeys)
		{
			if (other.m_aFactionKeys.Contains(key))
				return true;
		}
		return false;
	}
}

//------------------------------------------------------------------------------------------------
//! An item taken in quantity. A literal prefab beats an item alias.
[BaseContainerProps(), RK29_ChoiceEntryTitle()]
class RK29_EntryItem : RK29_ChoiceEntryBase
{
	[Attribute(desc: "Item alias (faction-resolved through the alias catalog)", category: "29th")]
	string m_sAlias;

	[Attribute(desc: "Literal prefab. Wins over everything", params: "et", category: "29th")]
	ResourceName m_sPrefab;

	// A kit-level EXCLUSIVE item group is picked, not counted (RK29_KitIssue dispatches on kind),
	// so these three are inert there; None on such a group is an RK29_EntryNone.
	[Attribute("0", desc: "COUNTED/BUDGETED only (inert in EXCLUSIVE): fewest the player may take", category: "29th")]
	int m_iMin;

	[Attribute("0", desc: "COUNTED/BUDGETED only (inert in EXCLUSIVE): how many the default kit carries. Also what a BUDGETED group falls back to wholesale when picks overspend its budget", category: "29th")]
	int m_iDefault;

	[Attribute("-1", desc: "COUNTED/BUDGETED only (inert in EXCLUSIVE): most the player may take. -1 (the default) = no cap authored, which implies a ceiling of twice the default and at least 4, so an entry you never capped still cannot be asked for in absurd numbers. Never 0: to take an entry away, use an override's m_aContents. A hard ceiling caps every entry regardless, and the group budget, if any, still binds", category: "29th")]
	int m_iMax;

	[Attribute("1", desc: "BUDGETED only: what one costs against the group's m_iBudget. Ignored by EXCLUSIVE and COUNTED groups, which have no budget to spend against", category: "29th")]
	int m_iCost;

	[Attribute(desc: "What kind of item this is, a name from RK29_ItemTypes.conf. Only for a row that names a prefab itself: an alias brings its own type", category: "29th")]
	string m_sType;

	//------------------------------------------------------------------------------------------------
	override protected string PayloadId()
	{
		if (m_sAlias != "")
			return m_sAlias;
		if (m_sPrefab != ResourceName.Empty)
			return FilePath.StripPath(m_sPrefab);
		return "";
	}

	//------------------------------------------------------------------------------------------------
	override ResourceName PrefabFor(notnull RK29_KitSetup setup, string factionKey)
	{
		if (m_sPrefab != ResourceName.Empty)
			return m_sPrefab;
		if (m_sAlias == "")
			return ResourceName.Empty;
		return setup.ResolveAlias(m_sAlias, factionKey);
	}
}

//------------------------------------------------------------------------------------------------
class RK29_NoneEntryTitle : RK29_ChoiceEntryTitle
{
	//------------------------------------------------------------------------------------------------
	override protected string PayloadTitle(BaseContainer source)
	{
		return "None";
	}
}

//------------------------------------------------------------------------------------------------
//! Answering None is a deliberate pick, distinct from not having answered: RK29_KitIssue
//! empties a worn slot only on the explicit bare pick, and dresses the default for an untouched
//! group.
[BaseContainerProps(), RK29_NoneEntryTitle()]
class RK29_EntryNone : RK29_ChoiceEntryBase
{
	//! The None answer in paths and picks: "<group>/none". No offered row carries it - None is not a row
	//! there, so a block against it sets RK29_ResolvedGroup.m_bNoneBlocked. Not to be confused with
	//! "optics_none", which is a group.
	static const string ID = "none";

	//------------------------------------------------------------------------------------------------
	override string Id()
	{
		return ID;
	}
}

//------------------------------------------------------------------------------------------------
class RK29_EntryWeapon : RK29_ChoiceEntryBase
{
	string m_sWeapon;
	RK29_EBadge m_eBadge;

	//------------------------------------------------------------------------------------------------
	override protected string PayloadId()
	{
		return m_sWeapon;
	}

	//------------------------------------------------------------------------------------------------
	override RK29_GearDef Gear(notnull RK29_KitSetup setup)
	{
		return setup.m_Weapons.Find(m_sWeapon);
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), RK29_ChoiceEntryTitle()]
class RK29_EntryAttachment : RK29_ChoiceEntryBase
{
	[Attribute(desc: "Attachment id from the attachment catalog", category: "29th")]
	string m_sAttachment;

	//------------------------------------------------------------------------------------------------
	override protected string PayloadId()
	{
		return m_sAttachment;
	}

	//------------------------------------------------------------------------------------------------
	override RK29_GearDef Gear(notnull RK29_KitSetup setup)
	{
		return setup.FindAttachmentDef(m_sAttachment);
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), RK29_ChoiceEntryTitle()]
class RK29_EntryFacePaint : RK29_ChoiceEntryBase
{
	[Attribute("0", uiwidget: UIWidgets.ComboBox, desc: "Which of the side's painted heads this puts on", enums: ParamEnumArray.FromEnum(RK29_EFacePaint), category: "29th")]
	RK29_EFacePaint m_ePattern;
}

//------------------------------------------------------------------------------------------------
//! Where the round a group seats goes. A property of the group, not of where the group was
//! authored - deriving it from inline-vs-referenced made one authored count mean two things and
//! forced ten weapon definitions to copy their ammo blocks.
enum RK29_ELoadedSeat
{
	//! Counts are plain spares: no selector offered, nothing deducted.
	NONE = 0,
	//! The weapon's own chamber. The default, and why the attribute's defvalue is 1.
	OWN_MUZZLE = 1,
	//! The underbarrel launcher's chamber; the host rifle seats its own magazine from a second group.
	UNDERBARREL = 2,
}

//------------------------------------------------------------------------------------------------
class RK29_ChoiceGroupTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		source.Get("m_sId", title);
		if (title == "")
			title = "(unnamed group)";

		int kind = 0;
		source.Get("m_eKind", kind);
		if (kind == RK29_EChoiceKind.COUNTED)
			title += " [counted]";
		else if (kind == RK29_EChoiceKind.BUDGETED)
			title += " [budgeted]";

		// Get leaves the local alone when the conf never mentions the flag - default must be true
		bool enabled = true;
		if (source.Get("m_bEnabled", enabled) && !enabled)
			title = "(parked) " + title;
		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! What every group shares. Abstract - author a concrete subclass; every list that holds groups is
//! typed to one, so the bare class is unreachable from the Workbench tree. A conf naming it by hand
//! would deserialize with none of the subclass fields and read as a group that lost its kind and
//! budget rather than as an error.
[BaseContainerProps(insertable: false), RK29_ChoiceGroupTitle()]
class RK29_ChoiceGroup
{
	[Attribute(desc: "Id everything references this group by", category: "29th")]
	string m_sId;

	[Attribute(desc: "Section header in the picker. Empty = the id", category: "29th")]
	string m_sDisplayName;

	// A parked group is not a missing one: every reference to it resolves as absent, silently.
	[Attribute("1", desc: "Offer this group. Clear it to PARK the group and everything in it - the authoring stays, but every reference to it resolves as if absent. For shelving content (a future weapon, an ammo type) without deleting the authoring", category: "29th")]
	bool m_bEnabled;

	[Attribute(desc: "The choices. Entry type states what a choice resolves to, and must match the group's class - item entries in an RK29_ItemGroup, attachment entries in an RK29_AttachmentGroup. Add an RK29_EntryNone to any pick-one group that may be left empty, named in m_aDefaultList if the kit starts that way", category: "29th")]
	ref array<ref RK29_ChoiceEntryBase> m_aEntries;

	[Attribute(desc: "PICK-ONE groups: entry ids the kit starts on, best first, \"none\" included. The first one the kit really has wins, so one list serves every side, and the later names are the backups. On a gun's attachments, the first one the gun can take", category: "29th")]
	ref array<string> m_aDefaultList;

	[Attribute("0", uiwidget: UIWidgets.ComboBox, desc: "How this list is sorted in the menu. It sorts everything in the list: its own entries and what overrides add. Donor entries always come last. AS_WRITTEN = the order of m_aEntries, then what overrides add. Where the whole list sits among the others is m_aSectionOrder in RK29_KitSetup.conf", enums: ParamEnumArray.FromEnum(RK29_ESort), category: "29th")]
	RK29_ESort m_eSort;

	//------------------------------------------------------------------------------------------------
	string Id()
	{
		return m_sId;
	}

	//------------------------------------------------------------------------------------------------
	//! The catalog id this element points at, on a *Ref subclass. "" means the group is defined
	//! right here, and every reader tells the two apart by this and nothing else.
	string RefId()
	{
		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! Copies onto an offered group what only this class of list knows: its type, and what comes with it.
	void FillShape(notnull RK29_ResolvedGroup g)
	{
	}

	//------------------------------------------------------------------------------------------------
	//! Whether rows of this catalog list may be added to that group.
	bool Fits(notnull RK29_ResolvedGroup g)
	{
		return false;
	}
}

//------------------------------------------------------------------------------------------------
//! An item the kit wears rather than carries. Subclasses RK29_EntryItem on purpose, so every
//! RK29_EntryItem.Cast in the resolver and the menu keeps matching and no case is added for it.
//! Only the destination differs, at exactly one place: RK29_KitCompose.EmitAmmo. A slot holds one
//! thing, so author min/default/max as 1/1/1.
[BaseContainerProps(), RK29_ChoiceEntryTitle()]
class RK29_EntryEquipment : RK29_EntryItem
{
	[Attribute(desc: "SCR_EquipmentStorageSlot name off the character prefab - BinocularSlot, WristwatchSlot. This is what makes the entry worn instead of carried; empty would make it an ordinary item, so do not leave it empty", category: "29th")]
	string m_sSlot;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), RK29_ChoiceEntryTitle()]
class RK29_EntryGarment : RK29_EntryItem
{
	[Attribute(desc: "Garment id from the garment catalog, RK29_Garments.conf. Leave the alias and prefab fields empty: the garment states its prefab", category: "29th")]
	string m_sGarment;

	//------------------------------------------------------------------------------------------------
	override protected string PayloadId()
	{
		return m_sGarment;
	}

	//------------------------------------------------------------------------------------------------
	override RK29_GearDef Gear(notnull RK29_KitSetup setup)
	{
		return setup.m_Garments.Find(m_sGarment);
	}

	//------------------------------------------------------------------------------------------------
	override ResourceName PrefabFor(notnull RK29_KitSetup setup, string factionKey)
	{
		RK29_GearDef garment = Gear(setup);
		if (!garment)
			return ResourceName.Empty;
		return garment.Prefab();
	}
}

//------------------------------------------------------------------------------------------------
//! Things taken in quantity. Entries are RK29_EntryItem; the two fields below are what makes a
//! group countable and are inert on the other two group kinds.
[BaseContainerProps(), RK29_ChoiceGroupTitle()]
class RK29_ItemGroup : RK29_ChoiceGroup
{
	[Attribute("0", uiwidget: UIWidgets.ComboBox, desc: "Selection rule: pick one / per-entry counts / cost-weighted budget", enums: ParamEnumArray.FromEnum(RK29_EChoiceKind), category: "29th")]
	RK29_EChoiceKind m_eKind;
	[Attribute("0", desc: "BUDGETED: the point pool. Must cover the entries' default spend", category: "29th")]
	int m_iBudget;

	[Attribute("0", desc: "BUDGETED: how much of the pool must be spent for the kit to be issued. 0 (the default) = no floor. The picker still lets a player drop below it while they trade rows around - Apply Kit is what refuses, naming the group. A minimum over the budget is clamped to it, and the authored defaults must reach it or every fresh kit would be refused", category: "29th")]
	int m_iBudgetMin;

	//------------------------------------------------------------------------------------------------
	override void FillShape(notnull RK29_ResolvedGroup g)
	{
		g.m_eGroupType = RK29_EGroupType.ITEM;
		g.m_eKind = m_eKind;
		g.m_iBudget = m_iBudget;
		g.m_iBudgetMin = m_iBudgetMin;
		g.ClampBudgetMin();
	}

	//------------------------------------------------------------------------------------------------
	override bool Fits(notnull RK29_ResolvedGroup g)
	{
		return !g.IsWeaponGroup() && !g.IsClothingGroup() && !g.IsGearSetGroup() && !g.IsFacePaintGroup()
			&& !g.IsGarmentAttachmentGroup();
	}
}

//------------------------------------------------------------------------------------------------
//! A slot on a garment the kit fills: RHS night vision seats in the NVG slot of the helmet's
//! cloth-node storage, which no character slot can hold. The group
//! states its slot once, entries are ordinary RK29_EntryItem, author it EXCLUSIVE. Only the
//! destination differs from any other item row - RK29_KitCompose.EmitWornRow files the pick under
//! the garment and RK29_WornPass.DressGarmentAttachments seats it once the garment is worn. A host
//! without the slot enabled (the vanilla PASGT under RHS) greys every row: EnforceGarmentSlots.
[BaseContainerProps(), RK29_ChoiceGroupTitle()]
class RK29_GarmentAttachmentGroup : RK29_ItemGroup
{
	[Attribute(desc: "Loadout slot of the garment every entry rides on - Hat for a helmet. Not the slot on the garment; that is m_sSlot", category: "29th")]
	string m_sGarmentSlot;

	[Attribute(desc: "Slot ON that garment, by source name - NVG, BackVelcro, Rail_Right on an RHS helmet. Both names are required; the lint refuses a group missing either", category: "29th")]
	string m_sSlot;

	//! Off by default because the space is not free: the Loadout column is the kit's weapons and
	//! gear, and one line per garment slot would crowd it out. A slot's own panel is always the
	//! group's home whether this is set or not - see RK29_MenuTileColumn.StampGarmentLink.
	[Attribute("0", desc: "Also name this group in the Loadout tab, as one line that navigates to the garment it seats on. Off = it appears only under that garment, on the Appearance tab. On is for things notable enough to belong beside the weapons - night vision, which a player who never opens Appearance would otherwise never learn exists - and not for every pouch on a rig", category: "29th")]
	bool m_bSignpostInLoadout;

	[Attribute(desc: "Which of the side's clothes this list offers, by the m_sType names in its roster file, e.g. night_vision. A side without that type gets none. What the list starts on is its own m_aDefaultList", category: "29th")]
	ref array<string> m_aTypes;

	//------------------------------------------------------------------------------------------------
	override void FillShape(notnull RK29_ResolvedGroup g)
	{
		super.FillShape(g);
		g.m_eGroupType = RK29_EGroupType.GARMENT_ATTACHMENT;
		g.m_sGarmentSlot = m_sGarmentSlot;
		g.m_sSlotOnGarment = m_sSlot;
		g.m_bSignpostInLoadout = m_bSignpostInLoadout;
		if (m_aTypes)
			g.m_aIncludedGroups.Copy(m_aTypes);
	}

	//------------------------------------------------------------------------------------------------
	override bool Fits(notnull RK29_ResolvedGroup g)
	{
		return g.IsGarmentAttachmentGroup() && m_sGarmentSlot == g.m_sGarmentSlot && m_sSlot == g.m_sSlotOnGarment;
	}

	//------------------------------------------------------------------------------------------------
	void AddFromSide(string factionKey, notnull array<ref RK29_SideClothes> clothes)
	{
		if (!m_aTypes)
			return;

		if (!m_aEntries)
			m_aEntries = {};
		foreach (RK29_SideClothes held : clothes)
		{
			if (!held || !m_aTypes.Contains(held.m_sType))
				continue;
			AddGarments(factionKey, held.m_aGarments, false, held.m_sType);
			AddGarments(factionKey, held.m_aDonorGarments, true, held.m_sType);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void AddGarments(string factionKey, array<string> garments, bool donorOnly, string type)
	{
		if (!garments)
			return;

		foreach (string id : garments)
		{
			if (id == "" || id == RK29_EntryNone.ID)
				continue;
			RK29_SlotGarment made = RK29_SlotGarment.Make(id, donorOnly, type);
			made.m_aFactionKeys = {factionKey};
			m_aEntries.Insert(made);
		}
	}
}

//------------------------------------------------------------------------------------------------
//! A physical attachment point on a weapon, as an exclusive group. Whatever cannot mount on the
//! owning weapon drops out at validation, so a broad group can be offered to a gun taking half.
//!
//! Author on a kit's weapon slot, RK29_WeaponSlot.m_aAttachments: the slot offers it on
//! whichever gun is picked there. Only a weapon-owned group is capability-screened
//! (PruneUnmountable reads the owning weapon's prefab and its fit rules), and an ownerless
//! kit-level group is read downstream as the primary's - seated on weapon slot 0.
//!
//! There is no slot type here: the seat is derived from the mount types of the entries by
//! RK29_GroupResolver.DeriveSeatTypes into RK29_ResolvedGroup.m_aSeatTypes. The fields below are
//! author doctrine only.
[BaseContainerProps(), RK29_ChoiceGroupTitle()]
class RK29_AttachmentGroup : RK29_ChoiceGroup
{
	// No prefab can answer this: the SMAW's MBS seats in RHS's AttachmentMBS, which descends from
	// no optics class, and is a sight all the same.
	[Attribute("0", desc: "This point holds SIGHTS: its picks badge as magnified, carry zoom text, sort first among the gun's attachment sections, feed the mannequin's preview sight, and count toward the squad magnified tally. DOCTRINE - the physical seat is derived from the entries and is never authored", category: "29th")]
	bool m_bIsOpticsPoint;

	[Attribute("0", desc: "Optics offered through this group neither badge as magnified in the picker nor count toward the HUD magnified tally, even when the glass physically magnifies. Per-group, so the same optic can count in one kit's offer and not in another's", category: "29th")]
	bool m_bMagnifiedExempt;

	//------------------------------------------------------------------------------------------------
	override void FillShape(notnull RK29_ResolvedGroup g)
	{
		g.m_eGroupType = RK29_EGroupType.ATTACHMENT;
		g.m_bIsOpticsPoint = m_bIsOpticsPoint;
		g.m_bMagnifiedExempt = m_bMagnifiedExempt;
	}

	//------------------------------------------------------------------------------------------------
	void AddForSides(notnull array<string> factionKeys, notnull array<string> attachments)
	{
		if (!m_aEntries)
			m_aEntries = {};
		foreach (string id : attachments)
		{
			if (id == "")
				continue;
			RK29_EntryAttachment made = new RK29_EntryAttachment();
			made.m_sAttachment = id;
			made.m_bEnabled = true;
			made.m_aFactionKeys = {};
			made.m_aFactionKeys.Copy(factionKeys);
			m_aEntries.Insert(made);
		}
	}
}

//------------------------------------------------------------------------------------------------
//! The entry title plus how many adjustments the variant makes - "assistant (2 changes)" - so the
//! Workbench tree says which variant is the base and which differs without opening either.
class RK29_GearSetVariantTitle : RK29_ChoiceEntryTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		super._WB_GetCustomTitle(source, title);

		int count = 0;
		BaseContainerList changes = source.GetObjectArray("m_aAdjust");
		if (changes)
			count = changes.Count();
		changes = source.GetObjectArray("m_aContents");
		if (changes)
			count += changes.Count();

		if (count == 1)
			title += " (1 change)";
		else if (count > 1)
			title += " (" + count.ToString() + " changes)";
		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! One way of carrying a gear set - the TOW gunner with the launcher, the assistant with the pods.
//! States only how it differs from the gear set's groups, as adjustments over them. A variant
//! that changes nothing is an id and a name.
[BaseContainerProps(), RK29_GearSetVariantTitle()]
class RK29_GearSetVariant : RK29_ChoiceEntryBase
{
	[Attribute(desc: "Imageset holding the icon on this variant's row in the panel", params: "imageset", category: "29th")]
	ResourceName m_sIconImageset;

	[Attribute(desc: "Icon name in that imageset", category: "29th")]
	string m_sIconName;

	// Both fenced by construction: RK29_GearSetOffer.OfferGearSetGroups hands these only the set's own
	// groups, so a target outside them finds nothing. RK29_KitLint names such a target.
	[Attribute(desc: "What this variant goes without, or has on top: the same blocks a kit's overrides hold, reaching ONLY this gear set's own groups. m_sGroup \"tow_items\" without \"launcher\" takes the launcher away from the Assistant. Runs before m_aAdjust", category: "29th")]
	ref array<ref RK29_OverrideContents> m_aContents;

	[Attribute(desc: "How this variant changes the gear set's groups - the same adjustment blocks a kit's overrides hold, reaching ONLY this gear set's own groups: \"tow_items/pod\" changes that row's numbers, a bare \"m252_shells\" changes a budget. Applied after the groups as authored and before the kit's own overrides, so a kit still has the last word. No weapon axis", category: "29th")]
	ref array<ref RK29_OverrideAdjust> m_aAdjust;
}

//------------------------------------------------------------------------------------------------
//! A bundle the kit carries as a whole: ordinary item groups, and optionally the variants it is
//! carried as. Picked in an RK29_GearSetGroup; the pick issues nothing of itself - its groups do,
//! exactly as a weapon's ammo and attachment groups come along with the gun. The resolver offers
//! each group under its own id (overrides and exclusions name them like any other group), plus
//! "<set>_variant", the synthesized variant pick, where variants exist.
[BaseContainerProps(), RK29_ChoiceEntryTitle()]
class RK29_EntryGearSet : RK29_ChoiceEntryBase
{
	[Attribute(desc: "Picture on the gear set's tile and row, borrowed from this prefab's render. Wins over the imageset icon", params: "et", category: "29th")]
	ResourceName m_sIconPrefab;

	[Attribute(desc: "Imageset holding the tile's icon, used when no icon prefab is set", params: "imageset", category: "29th")]
	ResourceName m_sIconImageset;

	[Attribute(desc: "Icon name in that imageset", category: "29th")]
	string m_sIconName;

	[Attribute(desc: "What the gear set issues: ordinary item groups, written here or named by catalog id (RK29_ItemGroupRef), each shown as its own section in the panel under its display name. Any kind: COUNTED rows the player tunes, a BUDGETED pool, an EXCLUSIVE pick (with None if it allows one). A row with min = default = max is fixed - the panel shows it as a plain line. Give every group a FULL id of its own (\"tow_items\"), unique across every gear set - it is what overrides, exclusions and saved kits address", category: "29th")]
	ref array<ref RK29_ItemGroup> m_aGroups;

	[Attribute(desc: "The ways this gear set is carried; the player picks one under the set. Empty = carried one way only, as the groups are authored", category: "29th")]
	ref array<ref RK29_GearSetVariant> m_aVariants;

	[Attribute(desc: "Variant ids the gear set starts on, best first. The first one the side has wins", category: "29th")]
	ref array<string> m_aVariantDefaultList;

	[Attribute("Role", desc: "Header over the variant list in the panel", category: "29th")]
	string m_sVariantLabel;

	//! The variant pick a set makes is called after the set; its own lists carry the ids their author
	//! wrote, and only an unnamed one falls back to "<set>_items".
	protected static const string VARIANT_SUFFIX = "_variant";
	protected static const string ITEMS_SUFFIX = "_items";

	//------------------------------------------------------------------------------------------------
	static string VariantIdOf(string setId)
	{
		return setId + VARIANT_SUFFIX;
	}

	//------------------------------------------------------------------------------------------------
	//! The id one element of a set's group list is offered under: the catalog id a reference names,
	//! else the authored id, else the fallback.
	static string GroupIdOf(string setId, notnull RK29_ItemGroup authored)
	{
		string refId = authored.RefId();
		if (refId != "")
			return refId;
		if (authored.m_sId != "")
			return authored.m_sId;
		return setId + ITEMS_SUFFIX;
	}

	//------------------------------------------------------------------------------------------------
	//! Appends the ids of every group the set brings, read off the definition rather than the offer:
	//! a group the picked variant took away is not offered, and its pick must still go.
	//! Without the variant id it names only what a variant governs, which is what a variant switch
	//! clears.
	void CollectGroupIds(notnull array<string> outIds,
		bool withVariant = true)
	{
		if (m_sId == "")
			return;

		if (withVariant)
			outIds.Insert(VariantIdOf(m_sId));

		if (!m_aGroups)
			return;

		foreach (RK29_ItemGroup authored : m_aGroups)
		{
			if (!authored)
				continue;
			string id = GroupIdOf(m_sId, authored);
			if (!outIds.Contains(id))
				outIds.Insert(id);
		}
	}
}

//------------------------------------------------------------------------------------------------
//! The pick of one gear set. Always answers - no None - and its entries are RK29_EntryGearSet.
[BaseContainerProps(), RK29_ChoiceGroupTitle()]
class RK29_GearSetGroup : RK29_ChoiceGroup
{
	//------------------------------------------------------------------------------------------------
	override void FillShape(notnull RK29_ResolvedGroup g)
	{
		g.m_eGroupType = RK29_EGroupType.GEAR_SET;
	}

	//------------------------------------------------------------------------------------------------
	override bool Fits(notnull RK29_ResolvedGroup g)
	{
		return g.IsGearSetGroup();
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), RK29_ChoiceGroupTitle()]
class RK29_FacePaintGroup : RK29_ChoiceGroup
{
	//------------------------------------------------------------------------------------------------
	override void FillShape(notnull RK29_ResolvedGroup g)
	{
		g.m_eGroupType = RK29_EGroupType.FACE_PAINT;
	}

	//------------------------------------------------------------------------------------------------
	override bool Fits(notnull RK29_ResolvedGroup g)
	{
		return g.IsFacePaintGroup();
	}
}

//------------------------------------------------------------------------------------------------
//! Title for the by-id references: shows "<id> (catalog)".
class RK29_GroupRefTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		string r;
		source.Get("m_sRef", r);
		title = r + " (catalog)";
		return true;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), RK29_GroupRefTitle()]
class RK29_ItemGroupRef : RK29_ItemGroup
{
	[Attribute(desc: "Id of an item group in a choice catalog", category: "29th")]
	string m_sRef;

	//------------------------------------------------------------------------------------------------
	override string RefId()
	{
		return m_sRef;
	}
}

//------------------------------------------------------------------------------------------------
//! Choice group catalog - Configs/KitSystem/Catalogs/*.conf
[BaseContainerProps(configRoot: true)]
class RK29_ChoiceGroupCatalog : RK29_Catalog
{
	[Attribute(desc: "Item lists - carried items, counted or pick-one; a kit names them by id in its m_aItems", category: "29th")]
	ref array<ref RK29_ItemGroup> m_aItems;

	[Attribute(desc: "Gear set lists - a bundle picked whole, then the variant it is carried as; a kit names them by id in its m_aGearSets", category: "29th")]
	ref array<ref RK29_GearSetGroup> m_aGearSets;

	[Attribute(desc: "Attachment groups - what mounts on a weapon; a kit's weapon slot names them by id", category: "29th")]
	ref array<ref RK29_AttachmentGroup> m_aAttachments;

	[Attribute(desc: "Face paint lists - a side's 'face_paint' override adds one to its kits", category: "29th")]
	ref array<ref RK29_FacePaintGroup> m_aFacePaint;

	//------------------------------------------------------------------------------------------------
	override void MergeInto(notnull RK29_KitSetup setup, ResourceName source)
	{
		// one loop a kind: an array of a subclass is not an array of its base
		if (m_aItems)
		{
			foreach (RK29_ItemGroup g : m_aItems)
				Add(setup, g, source);
		}
		if (m_aGearSets)
		{
			foreach (RK29_GearSetGroup g : m_aGearSets)
				Add(setup, g, source);
		}
		if (m_aAttachments)
		{
			foreach (RK29_AttachmentGroup g : m_aAttachments)
				Add(setup, g, source);
		}
		if (m_aFacePaint)
		{
			foreach (RK29_FacePaintGroup g : m_aFacePaint)
				Add(setup, g, source);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A *Ref is a gear set's way of naming a shared group. In a catalog it is an empty shell.
	protected void Add(notnull RK29_KitSetup setup, RK29_ChoiceGroup group, ResourceName source)
	{
		if (!group)
			return;

		string refId = group.RefId();
		if (refId == "")
		{
			setup.m_ChoiceGroups.Add(group);
			return;
		}

		Print(string.Format("[RK29] config ERROR - choice catalog %1 states a"
			+ " reference to '%2'; a catalog holds DEFINITIONS only, so the entry is"
			+ " skipped. Write the id in the m_aItems of the kit that wants the list",
			source, refId), LogLevel.ERROR);
	}
}
