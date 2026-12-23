//------------------------------------------------------------------------------------------------
//! Drag to turn the mannequin, wheel to zoom. It sits on the workspace and tests the bounds itself, because
//! an ItemPreviewWidget does not reliably raise mouse events. Events it does not use answer false.
class RK29_MannequinCameraHandler : ScriptedWidgetEventHandler
{
	RK29_MannequinView m_View;

	//------------------------------------------------------------------------------------------------
	override bool OnMouseButtonDown(Widget w, int x, int y, int button)
	{
		if (button != 0 || !m_View || !m_View.CursorOverMannequin(x, y))
			return false;

		m_View.BeginMannequinDrag();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Not bounds-tested: a drag released outside the box has still ended.
	override bool OnMouseButtonUp(Widget w, int x, int y, int button)
	{
		if (button == 0 && m_View)
			m_View.EndMannequinDrag();
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool OnMouseWheel(Widget w, int x, int y, int wheel)
	{
		if (!m_View || !m_View.CursorOverMannequin(x, y))
			return false;

		m_View.ZoomMannequin(wheel);
		return true;
	}
}
