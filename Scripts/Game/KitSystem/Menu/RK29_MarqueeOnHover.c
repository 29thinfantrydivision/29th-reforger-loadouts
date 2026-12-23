//------------------------------------------------------------------------------------------------
//! A name too long for its row is shrunk a step or two, then scrolls while hovered. Vanilla's
//! SCR_AutomaticScrollComponent scrolls on focus, and hovering our rows gives none. The widget it sits on
//! must receive the cursor: "Ignore Cursor" 0 on a layout widget.
[BaseContainerProps()]
class RK29_MarqueeOnHover : SCR_ScriptedWidgetComponent
{
	//! Fixed steps, because a size fitted to each name makes rows of nearly the same length look different.
	protected const int FONT_STEP = 2;

	//! One reading speed for every row, so a smaller font moves fewer pixels a second. CHAR_ADVANCE is the
	//! width of a RobotoCondensed character as a share of its point size.
	protected const float READ_CHARS_PER_SEC = 9;
	protected const float CHAR_ADVANCE = 0.45;

	//! A new row measures zero until it is laid out, so the fit is tried this many times.
	protected const int FIT_TRIES = 5;

	[Attribute("NameFrame", desc: "The clipping window the text scrolls inside - carries RK29_ScrollAnimation", category: "29th")]
	protected string m_sFrameWidget;

	[Attribute("NameContent", desc: "The text that moves. Wider than the frame = there is something to scroll", category: "29th")]
	protected string m_sContentWidget;

	[Attribute("RowName", desc: "The one text inside the content that may shrink a step so more of it fits before anything has to scroll. Leave EMPTY where the content is not a single text (a chip strip): that content only gets the speed", category: "29th")]
	protected string m_sTextWidget;

	[Attribute("18", desc: "The Font Size the text widget is authored at - the ceiling the fit starts from, and the size every measurement is scaled against. Must match the layout or the fit reads the wrong width", category: "29th")]
	protected int m_iBaseFontSize;

	[Attribute("14", desc: "Smallest step the fit will take. Past this a name scrolls rather than shrinks - the row is a row, not a paragraph", category: "29th")]
	protected int m_iMinFontSize;

	protected Widget m_wFrame;
	protected Widget m_wContent;
	protected TextWidget m_wText;
	protected RK29_ScrollAnimation m_Anim;
	protected int m_iFontSize;
	protected int m_iFitTries;

	//------------------------------------------------------------------------------------------------
	//! Screen pixels. False while either is not laid out yet.
	protected bool Measure(out float frameX, out float contentX)
	{
		if (!m_wFrame || !m_wContent)
			return false;

		float frameY, contentY;
		m_wFrame.GetScreenSize(frameX, frameY);
		m_wContent.GetScreenSize(contentX, contentY);
		return frameX > 0 && contentX > 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Measured once: text width follows point size closely, and measuring after each SetExactFontSize would
	//! show every step. A row whose text is changed in place has to call this again.
	void Fit()
	{
		if (!m_wText || m_iBaseFontSize <= 0)
			return;

		float frameX, contentX;
		if (!Measure(frameX, contentX))
		{
			m_iFitTries++;
			if (m_iFitTries < FIT_TRIES && GetGame() && GetGame().GetCallqueue())
				GetGame().GetCallqueue().CallLater(Fit, 0);

			return;
		}

		m_iFitTries = 0;

		float atBase = contentX * m_iBaseFontSize / m_iFontSize;

		int size = m_iBaseFontSize;
		while (size - FONT_STEP >= m_iMinFontSize && atBase * size / m_iBaseFontSize > frameX)
			size -= FONT_STEP;

		if (size == m_iFontSize)
			return;

		m_iFontSize = size;
		m_wText.SetExactFontSize(size);
	}

	//------------------------------------------------------------------------------------------------
	protected void Rest()
	{
		if (!m_Anim)
			return;

		m_Anim.AnimationStop();
		m_Anim.ResetPosition();
	}

	//------------------------------------------------------------------------------------------------
	//! Measured on every hover, because the row's text changes in place.
	override bool OnMouseEnter(Widget w, int x, int y)
	{
		float frameX, contentX;
		if (m_Anim && Measure(frameX, contentX) && contentX > frameX)
		{
			float pxPerSec = READ_CHARS_PER_SEC * CHAR_ADVANCE * m_iFontSize;
			m_Anim.SetSpeedPxPerSec(GetGame().GetWorkspace().DPIScale(pxPerSec));
			m_Anim.AnimationStart();
		}

		// false, because the row below also shows the hover tip
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool OnMouseLeave(Widget w, Widget enterW, int x, int y)
	{
		// entering a child of the row is not leaving it, as in RK29_HoverTip.OnHoverLeft
		Widget probe = enterW;
		for (int depth = 0; probe && depth < RK29_HoverTip.HOVER_PARENT_WALK; depth++)
		{
			if (probe == w)
				return false;
			probe = probe.GetParent();
		}
		Rest();
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);

		m_wFrame = w.FindAnyWidget(m_sFrameWidget);
		m_wContent = w.FindAnyWidget(m_sContentWidget);
		if (m_wFrame)
			m_Anim = RK29_ScrollAnimation.Cast(m_wFrame.FindHandler(RK29_ScrollAnimation));

		m_iFontSize = m_iBaseFontSize;
		if (m_sTextWidget != "" && m_wContent)
			m_wText = TextWidget.Cast(m_wContent.FindAnyWidget(m_sTextWidget));

		Rest();

		// the row gets its text after this returns, so the fit waits a frame
		if (m_wText && GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().CallLater(Fit, 0);
	}

	//------------------------------------------------------------------------------------------------
	override void HandlerDeattached(Widget w)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Fit);

		m_wFrame = null;
		m_wContent = null;
		m_wText = null;
		m_Anim = null;
		super.HandlerDeattached(w);
	}
}
