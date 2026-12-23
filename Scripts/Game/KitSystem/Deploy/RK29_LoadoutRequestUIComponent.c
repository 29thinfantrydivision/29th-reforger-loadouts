//------------------------------------------------------------------------------------------------
//! Icon and name of the Current Kit deploy row, and the list rebuild that makes the row appear. Vanilla reads
//! the icon off the row's prefab, which is the side's shared body, so every kit would look the same.
//------------------------------------------------------------------------------------------------
modded class SCR_LoadoutRequestUIComponent
{
	//------------------------------------------------------------------------------------------------
	override SCR_EditableEntityUIInfo GetUIInfo(SCR_BasePlayerLoadout loadout)
	{
		SCR_EditableEntityUIInfo stashed = RK29_StashedLoadoutUIInfo.Resolve(loadout);
		if (stashed)
			return stashed;
		return super.GetUIInfo(loadout);
	}

	//------------------------------------------------------------------------------------------------
	//! Writes the kit's name over vanilla's. Not done in GetLoadoutName(): that is the loadout's identity,
	//! and one object serves every player. Each of the four callers follows a vanilla write of its own, so
	//! none can go.
	protected void RK29_StampRowName(SCR_BasePlayerLoadout loadout)
	{
		string label = RK29_StashedLoadoutUIInfo.ResolveName(loadout);
		if (label == "")
			return;

		if (m_wLoadoutName)
			m_wLoadoutName.SetText(label);
		if (m_wLoadoutNameText)
			m_wLoadoutNameText.SetText(label);
		if (m_wExpandButtonName)
			m_wExpandButtonName.SetText(label);
	}

	//------------------------------------------------------------------------------------------------
	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);

		// vanilla returns early without a loadout manager or player controller, and GetPlayerLoadout() uses
		// m_PlyLoadoutComp unchecked
		if (!m_PlyLoadoutComp)
			return;

		RK29_StampRowName(GetPlayerLoadout());
	}

	//------------------------------------------------------------------------------------------------
	override protected void RequestPlayerLoadout(SCR_BasePlayerLoadout loadout)
	{
		super.RequestPlayerLoadout(loadout);
		RK29_StampRowName(loadout);
	}

	//------------------------------------------------------------------------------------------------
	//! After keyboard input vanilla leaves the preview alone, so the name must stay too.
	override protected void SetLoadoutPreview(SCR_BasePlayerLoadout loadout)
	{
		super.SetLoadoutPreview(loadout);

		InputManager inputManager = GetGame().GetInputManager();
		if (inputManager && inputManager.GetLastUsedInputDevice() == EInputDeviceType.KEYBOARD)
			return;

		if (!m_PreviewComp || !loadout)
			return;

		RK29_StampRowName(loadout);
	}

	//------------------------------------------------------------------------------------------------
	override void RefreshLoadoutPreview()
	{
		// vanilla uses m_PlyLoadoutComp unchecked, and it is null if there was no player controller on attach
		if (!m_PlyLoadoutComp)
			return;

		super.RefreshLoadoutPreview();

		SCR_BasePlayerLoadout loadout = m_PlyLoadoutComp.GetLoadout();
		RK29_StampRowName(loadout);

		// SetLoadoutPreview() is also the hover handler and ignores the call after keyboard input, which
		// would leave the previous kit on the mannequin
		InputManager inputManager = GetGame().GetInputManager();
		if (!inputManager || inputManager.GetLastUsedInputDevice() != EInputDeviceType.KEYBOARD)
			return;

		if (!m_PreviewComp || !loadout)
			return;

		m_PreviewedEntity = m_PreviewComp.SetPreviewedLoadout(loadout);
		if (m_wLoadoutPreview)
			m_wLoadoutPreview.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	//! Vanilla builds the rows only on menu open, faction change and group change, so one that becomes
	//! available later never shows. Do not call ShowAvailableLoadouts() instead: it ends by requesting a
	//! loadout, which can take the new kit off the player.
	void RK29_RefreshLoadoutList()
	{
		if (!m_LoadoutManager || !m_LoadoutSelector || !m_PlyFactionAffilComp || !m_PlyLoadoutComp)
			return;

		Faction faction = m_PlyFactionAffilComp.GetAffiliatedFaction();
		if (!faction)
			return;

		SCR_AIGroup group;
		if (m_PlayerControllerGroupComponent)
			group = m_PlayerControllerGroupComponent.GetPlayersGroup();

		SCR_Faction scrFaction = SCR_Faction.Cast(faction);
		array<ref SCR_BasePlayerLoadout> loadouts = {};
		if (group && scrFaction && scrFaction.IsGroupRolesConfigured())
			m_LoadoutManager.GetPlayerLoadoutsByGroup(group, faction, loadouts);
		else
			m_LoadoutManager.GetPlayerLoadoutsByFaction(faction, loadouts);

		m_LoadoutSelector.ClearAll();
		foreach (SCR_BasePlayerLoadout loadout : loadouts)
		{
			if (loadout && loadout.IsLoadoutAvailableClient())
				m_LoadoutSelector.AddItem(loadout, true);
		}

		SCR_BasePlayerLoadout assigned = m_PlyLoadoutComp.GetLoadout();
		if (assigned)
			m_LoadoutSelector.SetSelected(assigned);
	}
}
