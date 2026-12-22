//------------------------------------------------------------------------------------------------
enum RK29_ESlotEmpty
{
	NO,
	ALLOWED,
	STARTS_EMPTY,
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sType")]
class RK29_SideGuns
{
	[Attribute(desc: "Name the weapon slots ask for these guns by, e.g. rifles", category: "29th")]
	string m_sType;

	[Attribute(desc: "Guns anyone may take, ids from RK29_Weapons.conf. The first is what a slot starts on, unless m_aDefaultList names another", category: "29th")]
	ref array<string> m_aGuns;

	[Attribute(desc: "Guns shown with the rifle sharpshooter badge, listed after the others. The mark stops nobody taking them", category: "29th")]
	ref array<string> m_aBadgeGuns;

	[Attribute(desc: "Guns marked Donor Only, listed last. The mark stops nobody taking them", category: "29th")]
	ref array<string> m_aDonorGuns;

	[Attribute("0", desc: "A slot taking this type starts empty on this side, where the slot may be left empty at all", category: "29th")]
	bool m_bStartsEmpty;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_WeaponSlot
{
	[Attribute(desc: "Id overrides and exclusions reach this slot by, e.g. primary", category: "29th")]
	string m_sId;

	[Attribute(desc: "Section header in the picker. Empty = the id", category: "29th")]
	string m_sDisplayName;

	[Attribute(desc: "Which of the side's guns this slot takes, by the m_sType names in its roster file. A type the side has no guns of adds nothing. \"m_aTypes +{\" adds to what is inherited, a bare \"{\" replaces it", category: "29th")]
	ref array<string> m_aTypes;

	[Attribute(desc: "Guns anyone may take, ids from RK29_Weapons.conf. These come on top of what m_aTypes brings", category: "29th")]
	ref array<string> m_aGuns;

	[Attribute(desc: "Guns shown with the rifle sharpshooter badge, listed after the others. The mark stops nobody taking them", category: "29th")]
	ref array<string> m_aBadgeGuns;

	[Attribute(desc: "Guns marked Donor Only, listed last. The mark stops nobody taking them", category: "29th")]
	ref array<string> m_aDonorGuns;

	[Attribute(desc: "Guns the slot starts on, best first. The first one it has wins, before the roster's own m_aDefaultList. EMPTY = the roster's, then the first gun listed", category: "29th")]
	ref array<string> m_aDefaultList;

	[Attribute("0", uiwidget: UIWidgets.ComboBox, desc: "May the player leave this slot empty? STARTS_EMPTY = yes, and it starts that way unless its own m_aDefaultList names a gun", enums: ParamEnumArray.FromEnum(RK29_ESlotEmpty), category: "29th")]
	RK29_ESlotEmpty m_eEmpty;

	[Attribute(desc: "Attachment lists this slot offers on whichever gun is picked in it, by id (RK29_Choices.conf) - only the parts that fit that gun show. A role or kit ADDS to what it inherits with \"m_aAttachments +{\"; a bare \"{\" replaces the whole inherited list and is warned of at boot. To swap one list for another, use an override's substitution", category: "29th")]
	ref array<string> m_aAttachments;
}

//------------------------------------------------------------------------------------------------
class RK29_SlotGuns : RK29_ChoiceGroup
{
	ref array<string> m_aAttachments = {};

	//------------------------------------------------------------------------------------------------
	static RK29_SlotGuns Make(notnull RK29_WeaponSlot slot, notnull RK29_ClassSetup cls)
	{
		RK29_SlotGuns made = new RK29_SlotGuns();
		made.m_sId = slot.m_sId;
		made.m_sDisplayName = slot.m_sDisplayName;
		made.m_bEnabled = true;
		made.m_eSort = RK29_ESort.GUN_TYPE;
		made.m_aEntries = {};
		made.m_aDefaultList = {};
		if (slot.m_aAttachments)
			made.m_aAttachments.Copy(slot.m_aAttachments);

		bool startsEmpty = slot.m_eEmpty == RK29_ESlotEmpty.STARTS_EMPTY;
		if (slot.m_aTypes)
		{
			foreach (string type : slot.m_aTypes)
			{
				RK29_SideGuns guns = cls.FindSideGuns(type);
				if (!guns)
					continue;
				made.AddGuns(guns.m_aGuns, guns.m_aBadgeGuns, guns.m_aDonorGuns);
				startsEmpty = startsEmpty || guns.m_bStartsEmpty;
			}
		}
		made.AddGuns(slot.m_aGuns, slot.m_aBadgeGuns, slot.m_aDonorGuns);

		made.StartOn(slot.m_aDefaultList);
		if (slot.m_eEmpty != RK29_ESlotEmpty.NO)
			made.AllowEmpty(startsEmpty);
		made.StartOn(cls.m_aSideDefaultList);
		foreach (RK29_ChoiceEntryBase e : made.m_aEntries)
		{
			RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e);
			if (gun && !gun.m_bDonorOnly)
				made.m_aDefaultList.Insert(gun.m_sWeapon);
		}
		return made;
	}

	//------------------------------------------------------------------------------------------------
	bool Holds(string gunId)
	{
		foreach (RK29_ChoiceEntryBase e : m_aEntries)
		{
			RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e);
			if (gun && gun.m_sWeapon == gunId)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	bool HoldsAGun()
	{
		foreach (RK29_ChoiceEntryBase e : m_aEntries)
		{
			if (RK29_EntryWeapon.Cast(e))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddGuns(array<string> plain, array<string> badge, array<string> donor)
	{
		AddMarked(plain, RK29_EBadge.NONE, false);
		AddMarked(badge, RK29_EBadge.SHARPSHOOTER_RIFLE, false);
		AddMarked(donor, RK29_EBadge.NONE, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddMarked(array<string> guns, RK29_EBadge badge, bool donorOnly)
	{
		if (!guns)
			return;

		foreach (string id : guns)
		{
			if (id == "")
				continue;
			RK29_EntryWeapon made = new RK29_EntryWeapon();
			made.m_sWeapon = id;
			made.m_bEnabled = true;
			made.m_eBadge = badge;
			made.m_bDonorOnly = donorOnly;
			m_aEntries.Insert(made);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void AllowEmpty(bool startsEmpty)
	{
		RK29_EntryNone made = new RK29_EntryNone();
		made.m_bEnabled = true;
		m_aEntries.Insert(made);
		if (startsEmpty)
			m_aDefaultList.Insert(RK29_KitResolve.NONE_ENTRY);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartOn(array<string> guns)
	{
		if (!guns)
			return;

		foreach (string id : guns)
		{
			if (Holds(id))
				m_aDefaultList.Insert(id);
		}
	}
}
