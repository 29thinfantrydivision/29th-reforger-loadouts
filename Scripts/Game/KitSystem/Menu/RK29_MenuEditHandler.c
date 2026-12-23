//------------------------------------------------------------------------------------------------
//! The menu's edit boxes: a count and a saved kit's name. The length is held here because vanilla's
//! EditBoxFilterComponent refuses every widget and "Max Length" only works on a box of several lines.
//------------------------------------------------------------------------------------------------
class RK29_MenuEditHandler : ScriptedWidgetEventHandler
{
	//! Up while the menu itself writes: SetText raises OnChange, finished, and answering that would write
	//! again until the stack runs out.
	protected static bool s_bWriting;

	RK29_MenuPanel m_Panel;
	ref RK29_MenuRowRef m_Row;
	int m_iMaxChars;
	bool m_bCommitOnFocusLost;

	//------------------------------------------------------------------------------------------------
	static void Write(notnull EditBoxWidget edit, string text)
	{
		if (edit.GetText() == text)
			return;

		s_bWriting = true;
		edit.SetText(text);
		s_bWriting = false;
	}

	//------------------------------------------------------------------------------------------------
	//! finished is Enter or the box losing the focus.
	override bool OnChange(Widget w, bool finished)
	{
		EditBoxWidget edit = EditBoxWidget.Cast(w);
		if (s_bWriting || !m_Panel || !edit)
			return false;

		string text = edit.GetText();
		if (text.Length() > m_iMaxChars)
			Write(edit, text.Substring(0, m_iMaxChars));

		if (finished)
			m_Panel.OnTyped(edit, m_Row);
		else
			m_Panel.OnTyping();
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool OnFocusLost(Widget w, int x, int y)
	{
		EditBoxWidget edit = EditBoxWidget.Cast(w);
		if (m_bCommitOnFocusLost && edit && m_Panel && !m_Panel.IsTornDown())
			m_Panel.OnTyped(edit, m_Row);
		return false;
	}
}
