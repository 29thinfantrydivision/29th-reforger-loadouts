//------------------------------------------------------------------------------------------------
//! One kit's complete content story - Configs/KitSystem/Kits/**.conf. A weapon or clothing slot takes
//! its side's gear by type; item lists and gear sets are named by their id in RK29_Choices.conf. A
//! worn slot nothing answers stays empty.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
//! A face paint pattern, matched by the name ending of the faction's Headcamo heads - never by
//! list position: vanilla's Head_White_08 lists _02 before _01.
enum RK29_EFacePaint
{
	NONE,			//!< nothing - a fresh row reads as unset rather than as a pattern
	PATTERN_01,		//!< the "_camo_<faction>_01" heads
	PATTERN_02		//!< the "_camo_<faction>_02" heads
}

//------------------------------------------------------------------------------------------------
//! Compositions may inherit each other (conf-from-conf).
[BaseContainerProps(configRoot: true)]
class RK29_KitComposition
{
	[Attribute(desc: "Weapon slots - each says which of its side's guns go in it. Open an inherited slot to change it, so the kit never has more slots than the body", category: "29th")]
	ref array<ref RK29_WeaponSlot> m_aWeapons;

	[Attribute(desc: "Clothing slots - each says which of its side's clothes go in it. Open an inherited slot to change it: a second one for the same slot is ignored. A worn slot no kit names stays empty", category: "29th")]
	ref array<ref RK29_ClothingSlot> m_aClothing;

	[Attribute(desc: "Lists of carried items this kit has, by their id in RK29_Choices.conf, e.g. medical. A role or a side's kit adds to the inherited ones with '+'; without it, it replaces them all", category: "29th")]
	ref array<string> m_aItems;

	[Attribute(desc: "Gear set lists this kit has, by their id in RK29_Choices.conf, e.g. emplacements. Adds to the inherited ones with '+', as m_aItems does", category: "29th")]
	ref array<string> m_aGearSets;

	[Attribute(desc: "Which role this kit is, e.g. rifleman: what a script taking gear tags away from a role reaches. Stated once on the shared role file; faction kits inherit it", category: "29th")]
	string m_sRole;

	[Attribute(desc: "How heavily this kit is supplied with ammunition, a load from RK29_AmmoLoads.conf, e.g. heavy. EMPTY = normal. Stated once on the shared role file; faction kits inherit it", category: "29th")]
	string m_sAmmoLoad;

	[Attribute(desc: "This kit's doctrine, in ONE ordered list: an RK29_Override written inline, or an RK29_OverrideRef naming one from an override catalog. Applied in list order, so a role can set doctrine (bounds on 'grenades') that every inheriting faction kit gets and a faction kit appends its exceptions with '+'. The later step wins, for adjustments and substitutions alike - the position in this list decides, whether the step is inline or referenced", category: "29th")]
	ref array<ref RK29_OverrideStep> m_aOverrides;

	[Attribute(desc: "Choices this kit rules out on account of other choices - the belt gun forbidding the magazine rig. Applied in array order after the offer is whole, and a blocked entry counts as nothing, so an exclusion can never be answered by something an earlier exclusion already ruled out", category: "29th")]
	ref array<ref RK29_Exclusion> m_aExclusions;

	[Attribute(desc: "Icon, preview image and browser labels for this role - what it IS, stated beside its traits rather than in the roster. Faction kits inherit it and add at most a preview image. Leave the faction and its label out, they come from the roster that lists the kit. The roster keeps m_sDisplayName, the short picker label", category: "29th")]
	ref SCR_EditableEntityUIInfo m_UIInfo;

	[Attribute(uiwidget: UIWidgets.ComboBox, desc: "What this role is qualified at - a medic dresses wounds faster, a sapper builds faster. Declared on the shared role file so every faction's kits inherit it; a faction kit restating the list REPLACES it, and '+' appends. Applied to the body at kit apply, so re-kitting to another class drops them", enums: ParamEnumArray.FromEnum(RK29_ETrait), category: "29th")]
	ref array<RK29_ETrait> m_aTraits;

	[Attribute(desc: "What this kit does NOT take from its side's roster file: the name of one of the side's overrides. Written on a role it holds for that role on every side; a faction kit appends with '+'", category: "29th")]
	ref array<string> m_aSideOptOuts;

	[Attribute("0", desc: "Holiday easter egg: during a holiday window (UTC, by the server's clock) the server dresses the body in that holiday's garment, replacing whatever the kit wears in that slot - the windows and garments are the table in RK29_HolidayGear. Never offered in the picker or shown in the preview; skipped silently if the garment's mod is not loaded", category: "29th")]
	bool m_bHolidayGear;

	ref array<ref RK29_SlotGuns> m_aSlotGuns;

	ref array<ref RK29_SlotClothes> m_aSlotClothes;

	//------------------------------------------------------------------------------------------------
	void BuildSlots(notnull RK29_ClassSetup cls)
	{
		m_aSlotGuns = {};
		if (m_aWeapons)
		{
			foreach (RK29_WeaponSlot slot : m_aWeapons)
			{
				if (slot)
					m_aSlotGuns.Insert(RK29_SlotGuns.Make(slot, cls));
			}
		}

		m_aSlotClothes = {};
		if (m_aClothing)
		{
			foreach (RK29_ClothingSlot worn : m_aClothing)
			{
				if (worn)
					m_aSlotClothes.Insert(RK29_SlotClothes.Make(worn, cls));
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	RK29_SlotClothes FindClothes(string slotOrType)
	{
		if (!m_aSlotClothes || slotOrType == "")
			return null;

		foreach (RK29_SlotClothes clothes : m_aSlotClothes)
		{
			if (clothes.m_sId == slotOrType || clothes.m_aTypes.Contains(slotOrType))
				return clothes;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	void CollectSlots(notnull array<RK29_ChoiceGroup> outGroups)
	{
		if (m_aSlotGuns)
		{
			foreach (RK29_SlotGuns guns : m_aSlotGuns)
			{
				outGroups.Insert(guns);
			}
		}
		if (m_aSlotClothes)
		{
			foreach (RK29_SlotClothes clothes : m_aSlotClothes)
			{
				outGroups.Insert(clothes);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	void CollectListNames(notnull array<string> outNames)
	{
		if (m_aItems)
			outNames.InsertAll(m_aItems);
		if (m_aGearSets)
			outNames.InsertAll(m_aGearSets);
	}
}
