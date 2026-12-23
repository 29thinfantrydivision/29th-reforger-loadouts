//------------------------------------------------------------------------------------------------
//! Keeps the keybind backup in step with the vanilla controls settings. The rows come from
//! Configs/System/keyBindingMenu.conf. Do not build them in script: a row can only be rebound when its
//! m_sPreset names a FilterPreset on the action's source.
//------------------------------------------------------------------------------------------------
modded class SCR_KeybindSetting
{
	//------------------------------------------------------------------------------------------------
	override protected void InsertCategoriesToComboBox()
	{
		// the settings can be opened from the main menu, before any world runs the restore
		RK29_KeybindPrefs.RestoreOnce();
		super.InsertCategoriesToComboBox();
	}

	//------------------------------------------------------------------------------------------------
	//! Every edit of our rows passes through here.
	override void OnTabHide()
	{
		super.OnTabHide();
		RK29_KeybindPrefs.SyncFromEngine();
	}
}
