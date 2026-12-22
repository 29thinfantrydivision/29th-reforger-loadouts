//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sType")]
class RK29_SideClothes
{
	[Attribute(desc: "Name the clothing slots ask for these garments by, e.g. packs, or a list worn on them, e.g. night_vision. Overrides and exclusions can name it too, for what it brings", category: "29th")]
	string m_sType;

	[Attribute(desc: "Garments anyone may take, ids from RK29_Garments.conf. The first is what a slot starts on, unless m_aDefaultList names another. \"none\" lets the slot be left bare, and starts it bare when it comes first", category: "29th")]
	ref array<string> m_aGarments;

	[Attribute(desc: "Garments marked Donor Only, listed last. The mark stops nobody taking them", category: "29th")]
	ref array<string> m_aDonorGarments;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sSlot")]
class RK29_ClothingSlot
{
	[Attribute(desc: "Loadout slot this dresses - Hat, Jacket, ArmoredVest, Vest, Back, HandWear, Pants, Boots. Overrides and exclusions reach it by this name", category: "29th")]
	string m_sSlot;

	[Attribute(desc: "Section header in the picker. Empty = the slot's name", category: "29th")]
	string m_sDisplayName;

	[Attribute(desc: "Which of the side's clothes this slot takes, by the m_sType names in its roster file. For a special type the side does not list, such as jackets_crew, it takes the ordinary one, jackets; a type with no ordinary one adds nothing. \"none\" among them lets the slot be left bare, and starts it bare when it comes first. \"m_aTypes +{\" adds to what is inherited, a bare \"{\" replaces it", category: "29th")]
	ref array<string> m_aTypes;

	[Attribute(desc: "Garments anyone may take, ids from RK29_Garments.conf. These come on top of what m_aTypes brings. \"none\" lets the slot be left bare", category: "29th")]
	ref array<string> m_aGarments;

	[Attribute(desc: "Garments marked Donor Only, listed last. The mark stops nobody taking them", category: "29th")]
	ref array<string> m_aDonorGarments;

	[Attribute(desc: "Garments the slot starts on, best first, \"none\" included. The first one it has wins, so a role can name one per side. EMPTY = the roster's own m_aDefaultList, then the first one listed", category: "29th")]
	ref array<string> m_aDefaultList;

	//------------------------------------------------------------------------------------------------
	RK29_ClothingSlot With(notnull RK29_ClothingSlot more)
	{
		RK29_ClothingSlot made = RK29_ClothingSlot.Cast(Clone());
		if (more.m_sDisplayName != "")
			made.m_sDisplayName = more.m_sDisplayName;
		made.m_aTypes = RK29_SlotFill.Joined(m_aTypes, more.m_aTypes);
		made.m_aGarments = RK29_SlotFill.Joined(m_aGarments, more.m_aGarments);
		made.m_aDonorGarments = RK29_SlotFill.Joined(m_aDonorGarments, more.m_aDonorGarments);
		made.m_aDefaultList = RK29_SlotFill.Joined(more.m_aDefaultList, m_aDefaultList);
		return made;
	}
}

//------------------------------------------------------------------------------------------------
class RK29_SlotGarment : RK29_EntryGarment
{
	string m_sFromType;

	//------------------------------------------------------------------------------------------------
	static RK29_SlotGarment Make(string id, bool donorOnly, string type)
	{
		RK29_SlotGarment made = new RK29_SlotGarment();
		made.m_sGarment = id;
		made.m_sFromType = type;
		made.m_bEnabled = true;
		made.m_bDonorOnly = donorOnly;
		made.m_iMax = -1;
		made.m_iCost = 1;
		return made;
	}
}

//------------------------------------------------------------------------------------------------
class RK29_SlotClothes : RK29_ItemGroup
{
	protected static const string PACK_SLOT = "Back";

	ref array<string> m_aTypes = {};

	//------------------------------------------------------------------------------------------------
	override void FillShape(notnull RK29_ResolvedGroup g)
	{
		super.FillShape(g);
		g.m_eGroupType = RK29_EGroupType.CLOTHING;
		g.m_sWornSlot = m_sId;
		g.m_aIncludedGroups.Copy(m_aTypes);
	}

	//------------------------------------------------------------------------------------------------
	static RK29_SlotClothes Make(notnull RK29_ClothingSlot slot, notnull RK29_SideKit sideKit)
	{
		RK29_SlotClothes made = new RK29_SlotClothes();
		made.m_sId = slot.m_sSlot;
		made.m_sDisplayName = slot.m_sDisplayName;
		made.m_bEnabled = true;
		made.m_eKind = RK29_EChoiceKind.EXCLUSIVE;
		made.m_eSort = RK29_ESort.NAME;
		if (slot.m_sSlot == PACK_SLOT)
			made.m_eSort = RK29_ESort.STORAGE;
		made.m_aEntries = {};
		made.m_aDefaultList = {};

		if (slot.m_aTypes)
		{
			foreach (string type : slot.m_aTypes)
			{
				if (type == RK29_EntryNone.ID)
				{
					RK29_SlotFill.AddNone(made);
					continue;
				}
				RK29_SideClothes clothes = sideKit.m_Side.FindClothes(type);
				if (!clothes || made.m_aTypes.Contains(clothes.m_sType))
					continue;
				made.m_aTypes.Insert(clothes.m_sType);
				made.AddGarments(clothes.m_aGarments, false, clothes.m_sType);
				made.AddGarments(clothes.m_aDonorGarments, true, clothes.m_sType);
			}
		}
		made.AddGarments(slot.m_aGarments, false, "");
		made.AddGarments(slot.m_aDonorGarments, true, "");

		RK29_SlotFill.StartOn(made, slot.m_aDefaultList);
		RK29_SlotFill.StartOn(made, sideKit.m_Side.m_aDefaultList);
		RK29_SlotFill.StartOnFirst(made);
		return made;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddGarments(array<string> garments, bool donorOnly, string type)
	{
		if (!garments)
			return;

		foreach (string id : garments)
		{
			if (id == "")
				continue;
			if (id == RK29_EntryNone.ID)
			{
				RK29_SlotFill.AddNone(this);
				continue;
			}
			m_aEntries.Insert(RK29_SlotGarment.Make(id, donorOnly, type));
		}
	}
}
