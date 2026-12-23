//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseContainerCustomTitleEnum(RK29_EBadge, "m_eBadge")]
class RK29_BadgeGuns
{
	[Attribute("0", uiwidget: UIWidgets.ComboBox, desc: "Badge these guns ask for, shown as its icon on their rows. Required. A new badge is added in RK29_Badges.c", enums: RK29_Badges.ParamEnums(), category: "29th")]
	RK29_EBadge m_eBadge;

	[Attribute(desc: "Guns that show it, ids from RK29_Weapons.conf", category: "29th")]
	ref array<string> m_aGuns;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sType")]
class RK29_SideGuns
{
	[Attribute(desc: "Name the weapon slots ask for these guns by, e.g. rifles", category: "29th")]
	string m_sType;

	[Attribute(desc: "Guns anyone may take, ids from RK29_Weapons.conf. The first is what a slot starts on, unless m_aDefaultList names another. \"none\" lets the slot be left empty, and starts it empty when it comes first", category: "29th")]
	ref array<string> m_aGuns;

	[Attribute(desc: "Guns shown with a badge, listed after the others: one block a badge. The mark stops nobody taking them", category: "29th")]
	ref array<ref RK29_BadgeGuns> m_aBadgeGuns;

	[Attribute(desc: "Guns marked Donor Only, listed last. The mark stops nobody taking them", category: "29th")]
	ref array<string> m_aDonorGuns;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_WeaponSlot
{
	[Attribute(desc: "Id overrides and exclusions reach this slot by, e.g. primary", category: "29th")]
	string m_sId;

	[Attribute(desc: "Section header in the picker. Empty = the id", category: "29th")]
	string m_sDisplayName;

	[Attribute(desc: "Which of the side's guns this slot takes, by the m_sType names in its roster file. A type the side has no guns of adds nothing. \"none\" among them lets the slot be left empty, and starts it empty when it comes first. \"m_aTypes +{\" adds to what is inherited, a bare \"{\" replaces it", category: "29th")]
	ref array<string> m_aTypes;

	[Attribute(desc: "Guns anyone may take, ids from RK29_Weapons.conf. These come on top of what m_aTypes brings. \"none\" lets the slot be left empty", category: "29th")]
	ref array<string> m_aGuns;

	[Attribute(desc: "Guns shown with a badge, listed after the others: one block a badge. The mark stops nobody taking them", category: "29th")]
	ref array<ref RK29_BadgeGuns> m_aBadgeGuns;

	[Attribute(desc: "Guns marked Donor Only, listed last. The mark stops nobody taking them", category: "29th")]
	ref array<string> m_aDonorGuns;

	[Attribute(desc: "Guns the slot starts on, best first, \"none\" included. The first one it has wins, before the roster's own m_aDefaultList. EMPTY = the roster's, then the first one listed", category: "29th")]
	ref array<string> m_aDefaultList;

	[Attribute(desc: "Attachment lists this slot offers on whichever gun is picked in it, by id (RK29_Choices.conf) - only the parts that fit that gun show. A role or kit ADDS to what it inherits with \"m_aAttachments +{\"; a bare \"{\" replaces the whole inherited list and is warned of at boot. To swap one list for another, use an override's substitution", category: "29th")]
	ref array<string> m_aAttachments;

	//------------------------------------------------------------------------------------------------
	RK29_WeaponSlot With(notnull RK29_WeaponSlot more)
	{
		RK29_WeaponSlot made = RK29_WeaponSlot.Cast(Clone());
		if (more.m_sDisplayName != "")
			made.m_sDisplayName = more.m_sDisplayName;
		made.m_aTypes = RK29_SlotFill.Joined(m_aTypes, more.m_aTypes);
		made.m_aGuns = RK29_SlotFill.Joined(m_aGuns, more.m_aGuns);
		made.m_aDonorGuns = RK29_SlotFill.Joined(m_aDonorGuns, more.m_aDonorGuns);
		made.m_aDefaultList = RK29_SlotFill.Joined(more.m_aDefaultList, m_aDefaultList);
		made.m_aAttachments = RK29_SlotFill.Joined(m_aAttachments, more.m_aAttachments);
		made.m_aBadgeGuns = {};
		made.AddBadgeGuns(m_aBadgeGuns);
		made.AddBadgeGuns(more.m_aBadgeGuns);
		return made;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddBadgeGuns(array<ref RK29_BadgeGuns> badges)
	{
		if (!badges)
			return;
		foreach (RK29_BadgeGuns badge : badges)
			m_aBadgeGuns.Insert(badge);
	}
}

//------------------------------------------------------------------------------------------------
class RK29_SlotGuns : RK29_ChoiceGroup
{
	ref array<string> m_aAttachments = {};

	//------------------------------------------------------------------------------------------------
	override void FillShape(notnull RK29_ResolvedGroup g)
	{
		g.m_eGroupType = RK29_EGroupType.WEAPON;
		g.m_aAttachmentKinds.Copy(m_aAttachments);
	}

	//------------------------------------------------------------------------------------------------
	static RK29_SlotGuns Make(notnull RK29_WeaponSlot slot, notnull RK29_SideKit sideKit)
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

		if (slot.m_aTypes)
		{
			foreach (string type : slot.m_aTypes)
			{
				if (type == RK29_EntryNone.ID)
				{
					RK29_SlotFill.AddNone(made);
					continue;
				}
				RK29_SideGuns guns = sideKit.m_Side.FindGuns(type);
				if (guns)
					made.AddGuns(guns.m_aGuns, guns.m_aBadgeGuns, guns.m_aDonorGuns);
			}
		}
		made.AddGuns(slot.m_aGuns, slot.m_aBadgeGuns, slot.m_aDonorGuns);

		RK29_SlotFill.StartOn(made, slot.m_aDefaultList);
		RK29_SlotFill.StartOn(made, sideKit.m_Side.m_aDefaultList);
		RK29_SlotFill.StartOnFirst(made);
		return made;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddGuns(array<string> plain, array<ref RK29_BadgeGuns> badges, array<string> donor)
	{
		AddMarked(plain, RK29_EBadge.NONE, false);
		if (badges)
		{
			foreach (RK29_BadgeGuns badge : badges)
			{
				if (badge)
					AddMarked(badge.m_aGuns, badge.m_eBadge, false);
			}
		}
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
			if (id == RK29_EntryNone.ID)
			{
				RK29_SlotFill.AddNone(this);
				continue;
			}
			RK29_EntryWeapon made = new RK29_EntryWeapon();
			made.m_sWeapon = id;
			made.m_bEnabled = true;
			made.m_eBadge = badge;
			made.m_bDonorOnly = donorOnly;
			m_aEntries.Insert(made);
		}
	}
}
