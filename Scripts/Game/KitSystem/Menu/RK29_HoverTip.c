//------------------------------------------------------------------------------------------------
//! The loadout menu's hover tip: the panel, its text and wrapping, and the widget it is shown for.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
class RK29_HoverTip
{
	//! How far up OnHoverLeft looks for the owner. RK29_MarqueeOnHover walks the same rows and uses it too.
	static const int HOVER_PARENT_WALK = 10;

	protected static const float TIP_OFFSET_X = 8.0;
	protected static const float TIP_OFFSET_Y = 2.0;
	protected static const float TIP_RIGHT_MARGIN = 8.0;

	//! Characters, not pixels. The panel sizes to its content, so a wrapped tip is never cut. Text shown with
	//! keepLines skips the wrapping: its lines have to stay under this, or they run off the right edge.
	protected static const int TIP_CHARS_PER_LINE = 33;

	//! Null while the menu is closed; every call here is then a no-op.
	protected Widget m_wRoot;

	//! Never sized by script: the layout sizes it to its content.
	protected Widget m_wHoverTip;
	protected TextWidget m_wTipText;
	protected Widget m_wTipLayer;
	protected Widget m_wTipSupplyBox;
	protected Widget m_wTipSupplyGlyph;
	protected Widget m_wTipOwner;

	protected string m_sTipText;

	//------------------------------------------------------------------------------------------------
	void Bind(Widget root)
	{
		m_wRoot = root;
	}

	//------------------------------------------------------------------------------------------------
	void Teardown()
	{
		HideHoverTip();

		m_wHoverTip = null;
		m_wTipText = null;
		m_wTipLayer = null;
		m_wTipSupplyBox = null;
		m_wTipSupplyGlyph = null;
		m_wRoot = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Placed in TipLayer's space, in layout units. The same text on the same owner does nothing: a child's
	//! bubbled enter arrives constantly, and showing the tip again flickers. It does not follow a scroll.
	void ShowHoverTip(Widget owner, string text, bool supplyIcon, bool keepLines = false)
	{
		if (!owner || text == "" || !m_wRoot)
			return;

		if (m_wTipOwner == owner && m_sTipText == text)
			return;

		if (!m_wHoverTip)
			m_wHoverTip = m_wRoot.FindAnyWidget("HoverTip");
		if (!m_wTipText)
			m_wTipText = TextWidget.Cast(m_wRoot.FindAnyWidget("TipText"));

		if (!m_wTipLayer)
			m_wTipLayer = m_wRoot.FindAnyWidget("TipLayer");
		if (!m_wHoverTip || !m_wTipText || !m_wTipLayer)
			return;

		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!ws)
			return;

		if (keepLines)
			m_wTipText.SetText(text);
		else
			m_wTipText.SetText(WrapTipText(text));

		if (!m_wTipSupplyBox)
			m_wTipSupplyBox = m_wRoot.FindAnyWidget("TipSupplySize");
		if (m_wTipSupplyBox)
			m_wTipSupplyBox.SetVisible(supplyIcon);

		if (!m_wTipSupplyGlyph)
			m_wTipSupplyGlyph = m_wRoot.FindAnyWidget("TipSupplyIcon");
		if (m_wTipSupplyGlyph)
			m_wTipSupplyGlyph.SetVisible(supplyIcon);

		float ownerX, ownerY, ownerW, ownerH, layerX, layerY;
		owner.GetScreenPos(ownerX, ownerY);
		owner.GetScreenSize(ownerW, ownerH);
		m_wTipLayer.GetScreenPos(layerX, layerY);

		float x = ws.DPIUnscale(ownerX - layerX) + TIP_OFFSET_X;
		float y = ws.DPIUnscale(ownerY + ownerH - layerY) + TIP_OFFSET_Y;

		// shown before it is measured: a hidden panel has no size
		m_wHoverTip.SetVisible(true);

		// keeps the tip on screen. A width of zero means it is not laid out yet, and then it is left alone
		float tipW, tipH, layerW, layerH;
		m_wHoverTip.GetScreenSize(tipW, tipH);
		m_wTipLayer.GetScreenSize(layerW, layerH);
		if (tipW > 0 && layerW > 0)
		{
			float rightLimit = ws.DPIUnscale(layerW) - ws.DPIUnscale(tipW) - TIP_RIGHT_MARGIN;
			if (x > rightLimit)
				x = rightLimit;
			if (x < 0)
				x = 0;

			if (y + ws.DPIUnscale(tipH) > ws.DPIUnscale(layerH))
				y = ws.DPIUnscale(ownerY - layerY) - ws.DPIUnscale(tipH) - TIP_OFFSET_Y;
		}

		FrameSlot.SetPos(m_wHoverTip, x, y);
		m_wTipOwner = owner;
		m_sTipText = text;
	}

	//------------------------------------------------------------------------------------------------
	//! Real line breaks, because capping the widget's width does not wrap the text. Counted in characters:
	//! GetTextSize gives no usable width. A word over the limit is left whole. Text with its own line breaks
	//! needs keepLines, because this counts across them.
	protected string WrapTipText(string text)
	{
		array<string> words = {};
		text.Split(" ", words, true);

		array<string> built = {};
		string line;

		foreach (string word : words)
		{
			if (line == "")
			{
				line = word;
				continue;
			}

			if (line.Length() + 1 + word.Length() <= TIP_CHARS_PER_LINE)
			{
				line = line + " " + word;
				continue;
			}

			built.Insert(line);
			line = word;
		}

		if (line != "")
			built.Insert(line);

		// only spaces
		if (built.IsEmpty())
			return text;

		string wrapped;
		foreach (int i, string one : built)
		{
			if (i > 0)
				wrapped = wrapped + "\n";

			wrapped = wrapped + one;
		}

		return wrapped;
	}

	//------------------------------------------------------------------------------------------------
	//! Entering a child of the widget is not leaving it. The owner check is there because enters and leaves
	//! arrive in no fixed order: a late leave must not close the tip of the next row.
	void OnHoverLeft(Widget w, Widget enterW)
	{
		Widget entered = enterW;
		for (int depth = 0; entered && depth < HOVER_PARENT_WALK; depth++)
		{
			if (entered == w)
				return;

			entered = entered.GetParent();
		}

		if (m_wTipOwner == w)
			HideHoverTip();
	}

	//------------------------------------------------------------------------------------------------
	void HideHoverTip()
	{
		if (m_wHoverTip)
			m_wHoverTip.SetVisible(false);

		m_wTipOwner = null;
		m_sTipText = "";
	}

	//------------------------------------------------------------------------------------------------
	//! A widget does not own its handlers: `store` keeps this one alive, and has to be emptied with the row.
	//! `keepLines` shows the text as it is, for a list that already has one item per line.
	void AttachHoverTip(notnull Widget target, string text,
		notnull array<ref RK29_HoverTipHandler> store, bool supplyIcon = false, bool keepLines = false)
	{
		if (text == "")
			return;

		RK29_HoverTipHandler handler = new RK29_HoverTipHandler();
		handler.m_Tip = this;
		handler.m_sText = text;
		handler.m_bSupplyIcon = supplyIcon;
		handler.m_bKeepLines = keepLines;
		store.Insert(handler);

		target.AddHandler(handler);
	}
}
