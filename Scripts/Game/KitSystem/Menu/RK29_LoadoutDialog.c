//------------------------------------------------------------------------------------------------
//! The loadout menu's dialog, so ESC can go back a step before it closes. CreateFromPreset takes this object
//! as the dialog only because ConfigurableDialog.layout has no dialog handler on its root.
//------------------------------------------------------------------------------------------------
class RK29_LoadoutDialog : SCR_ConfigurableDialogUi
{
	//! Not a ref: the menu owns the dialog.
	RK29_LoadoutMenu m_Menu;

	//------------------------------------------------------------------------------------------------
	//! The confirm button plays its own click after the activation, over the sound of a refused Apply. Muted,
	//! so OnConfirm picks the sound.
	override void OnMenuOpen(SCR_ConfigurableDialogUiPreset preset)
	{
		super.OnMenuOpen(preset);

		SCR_InputButtonComponent confirm = FindButton(BUTTON_CONFIRM);
		if (confirm)
			confirm.SetClickedSound(string.Empty);
	}

	//------------------------------------------------------------------------------------------------
	//! Refused before the base call, because vanilla's OnConfirm closes the dialog.
	override protected void OnConfirm()
	{
		if (m_Menu && m_Menu.RefuseApply())
			return;

		SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.CLICK);
		super.OnConfirm();
	}

	//------------------------------------------------------------------------------------------------
	//! ESC and the Close button.
	override protected void OnCancel()
	{
		if (m_Menu && m_Menu.RetreatFromDetail())
			return;

		super.OnCancel();
	}

	//------------------------------------------------------------------------------------------------
	//! Also runs when the engine closes the menu (a death, the round's end). Internal_Close is skipped then,
	//! so m_OnClose never fires and nothing else would clean up the mannequin and its camera handler.
	override void OnMenuClose()
	{
		super.OnMenuClose();
		if (m_Menu)
			m_Menu.OnDialogClosedByEngine();
	}
}
