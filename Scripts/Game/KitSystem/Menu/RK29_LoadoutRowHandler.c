//------------------------------------------------------------------------------------------------
//! Which row a click is for. The button component carries this object and calls the panel; only a mouse-aware
//! row hears the mouse itself.
//------------------------------------------------------------------------------------------------
class RK29_LoadoutRowHandler : ScriptedWidgetEventHandler
{
	RK29_MenuPanel m_Panel;
	RK29_EMenuRowKind m_eKind;
	ref RK29_MenuRowRef m_Row;
	protected int m_iMouseButton = MouseState.LEFT;

	//------------------------------------------------------------------------------------------------
	//! Noted here because the click does not say which button it was. Never in OnClick: the button component
	//! moves the focus in its own OnClick, and then the handlers after it miss that click.
	override bool OnMouseButtonDown(Widget w, int x, int y, int button)
	{
		if (!m_Panel)
			return false;

		m_iMouseButton = button;
		if (button == MouseState.LEFT)
			m_Panel.OnRowPressed(m_Row);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Also raised on the row the press began on, so a drag can end anywhere.
	override bool OnMouseButtonUp(Widget w, int x, int y, int button)
	{
		if (m_Panel && button == MouseState.LEFT)
			m_Panel.OnRowReleased(m_Row);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Forgotten once read: Enter and a gamepad click with no press.
	int TakeMouseButton()
	{
		int button = m_iMouseButton;
		m_iMouseButton = MouseState.LEFT;
		return button;
	}
}
