//------------------------------------------------------------------------------------------------
//! Hover text on one widget. Not vanilla's SCR_ScriptedWidgetTooltip, which opens after an engine delay no
//! attribute changes. Both events answer false, because the widget still needs its click and its marquee.
class RK29_HoverTipHandler : ScriptedWidgetEventHandler
{
	RK29_HoverTip m_Tip;
	string m_sText;

	//! Draws the supplies icon after the text.
	bool m_bSupplyIcon;

	bool m_bKeepLines;

	//! What the tip is shown for, never the event's widget: a child's bubbled enter would move the tip to the
	//! child.
	protected Widget m_wTarget;

	//------------------------------------------------------------------------------------------------
	override void HandlerAttached(Widget w)
	{
		m_wTarget = w;
	}

	//------------------------------------------------------------------------------------------------
	override bool OnMouseEnter(Widget w, int x, int y)
	{
		if (m_Tip && m_wTarget)
			m_Tip.ShowHoverTip(m_wTarget, m_sText, m_bSupplyIcon, m_bKeepLines);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool OnMouseLeave(Widget w, Widget enterW, int x, int y)
	{
		if (m_Tip && m_wTarget)
			m_Tip.OnHoverLeft(m_wTarget, enterW);
		return false;
	}
}
