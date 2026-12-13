//------------------------------------------------------------------------------------------------
//! One kit's complete content story - Configs/KitSystem/Kits/**.conf. A kit's groups are its five
//! sections: a *Ref element points at a catalog group by id, anything else is defined inline. A
//! later clothing group on a slot replaces an earlier one, and parent-conf elements come before
//! the child's, so a kit's own hat beats the shared hat. A worn slot nothing answers stays empty.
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
class RK29_KitComposition : RK29_ChoiceGroupSet
{
	[Attribute(desc: "This kit's doctrine, in ONE ordered list: an RK29_Override written inline, or an RK29_OverrideRef naming one from an override catalog. Applied in list order, so a role can set doctrine (mag bounds on 'assault_ammo') that every inheriting faction kit gets and a faction kit appends its exceptions with '+'. Later wins for adjustments, FIRST wins for substitutions - the position in this list decides both, whether the step is inline or referenced", category: "29th")]
	ref array<ref RK29_OverrideStep> m_aOverrides;

	[Attribute(desc: "Choices this kit rules out on account of other choices - the belt gun forbidding the magazine rig. Applied in array order after the offer is whole, and a blocked entry counts as nothing, so an exclusion can never be answered by something an earlier exclusion already ruled out", category: "29th")]
	ref array<ref RK29_Exclusion> m_aExclusions;

	[Attribute(desc: "Icon, preview image and browser labels for this role - what it IS, stated beside its traits rather than in the roster. Faction kits inherit it and add only what differs (preview image, faction). The roster keeps m_sDisplayName, the short picker label", category: "29th")]
	ref SCR_EditableEntityUIInfo m_UIInfo;

	[Attribute(uiwidget: UIWidgets.ComboBox, desc: "What this role is qualified at - a medic dresses wounds faster, a sapper builds faster. Declared on the shared role file so every faction's kits inherit it; a faction kit restating the list REPLACES it, and '+' appends. Applied to the body at kit apply, so re-kitting to another class drops them", enums: ParamEnumArray.FromEnum(RK29_ETrait), category: "29th")]
	ref array<RK29_ETrait> m_aTraits;

	[Attribute(uiwidget: UIWidgets.ComboBox, desc: "Face paint patterns this kit lets the player choose, as a Face Paint row on the Appearance tab: None plus every pattern listed, None being the standing answer. Empty = what the side's roster lists. Whatever is answered is applied at kit apply, None washing any paint back to the plain face, so re-kitting to another class takes it off. A faction kit restating the list REPLACES it", enums: ParamEnumArray.FromEnum(RK29_EFacePaint), category: "29th")]
	ref array<RK29_EFacePaint> m_aFacePaint;

	[Attribute(uiwidget: UIWidgets.ComboBox, desc: "Which of the patterns in m_aFacePaint are marked Donor Only in the picker - the face paint rows are built from that list and have no entry to carry the flag themselves. DISPLAY ONLY, like the entry flag. A pattern named here and not offered above marks nothing. Empty = what the side's roster lists. A faction kit restating the list REPLACES it", enums: ParamEnumArray.FromEnum(RK29_EFacePaint), category: "29th")]
	ref array<RK29_EFacePaint> m_aDonorFacePaint;

	[Attribute(desc: "What this kit does NOT take from its side's roster file: the name of one of the side's overrides, or 'face_paint'. Written on a role it holds for that role on every side; a faction kit appends with '+'", category: "29th")]
	ref array<string> m_aSideOptOuts;

	[Attribute("0", desc: "Holiday easter egg: during a holiday window (UTC, by the server's clock) the server dresses the body in that holiday's garment, replacing whatever the kit wears in that slot - the windows and garments are the table in RK29_HolidayGear. Never offered in the picker or shown in the preview; skipped silently if the garment's mod is not loaded", category: "29th")]
	bool m_bHolidayGear;
}
