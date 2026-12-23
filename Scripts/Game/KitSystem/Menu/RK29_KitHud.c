//------------------------------------------------------------------------------------------------
//! The briefing HUD: how many of each kit the player's own side has, and how many carry magnified optics.
//------------------------------------------------------------------------------------------------
//! Every kit of the side with the same label, under the first one's icon.
class RK29_HudLine
{
	RK29_Kit m_Kit;
	int m_iAlive;
	int m_iMagnified;
}

//------------------------------------------------------------------------------------------------
class RK29_KitHud
{
	protected static const ResourceName HUD_LAYOUT = "{AB29C0FFEEB20033}UI/KitSystem/RK29_KitHud.layout";
	protected static const int TICK_MS = 1000;
	protected static const int HEADER_ROW_HEIGHT = 24;
	protected static const float BAND_BOTTOM_MARGIN = 16;

	protected static ref RK29_KitHud s_Instance;

	protected Widget m_wRoot;
	protected Widget m_wBand;
	protected float m_fBandTopY;
	protected Widget m_wRows;
	protected TextWidget m_wTitle;
	protected Widget m_wTimerCell;
	protected TextWidget m_wTimerMin;
	protected TextWidget m_wTimerSec;
	protected Widget m_wFooterRow;
	protected Widget m_wHeaderRow;
	protected bool m_bSubscribed;

	//! False when the table is stale or was never built. The counts invoker only fires when a count changes.
	protected bool m_bRowsPainted;

	//! A change of side changes no count, so the counts invoker does not fire for it. Tick compares this.
	protected string m_sPaintedFactionKey;
	protected static bool s_bHiddenReported;
	protected static bool s_bShownReported;
	protected static bool s_bLayoutWarned;

	//------------------------------------------------------------------------------------------------
	//! Once per world: statics survive a scenario change, the call queue does not.
	static void Boot()
	{
		if (System.IsConsoleApp())
			return;

		// the counts invoker belongs to the game mode and would keep calling the old HUD
		if (s_Instance)
		{
			GetGame().GetCallqueue().Remove(s_Instance.Tick);
			s_Instance.Unsubscribe();
		}
		s_bLayoutWarned = false;
		s_bHiddenReported = false;
		s_bShownReported = false;

		s_Instance = new RK29_KitHud();
		GetGame().GetCallqueue().CallLater(s_Instance.Tick, TICK_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (!mgr)
			return;

		bool show = mgr.Phase().IsBriefing();
		if (!show)
		{
			if (m_wRoot)
				m_wRoot.SetVisible(false);
			m_bRowsPainted = false;
			return;
		}

		EnsureWidgets();
		if (!m_wRoot)
			return;

		SubscribeCounts();

		// Rebuild does nothing while the root is hidden
		m_wRoot.SetVisible(true);
		UpdateTimer(mgr);

		if (RK29_KitHud.LocalFactionKey() != m_sPaintedFactionKey)
			m_bRowsPainted = false;

		if (!m_bRowsPainted)
			Rebuild();

		PlaceBand();

		if (!s_bShownReported && m_wRows)
		{
			s_bShownReported = true;
			float x, y;
			m_wRows.GetScreenPos(x, y);
			RK29_Log.Trace(string.Format("[RK29] HUD visible at screen %1,%2 | rows parent ok", x, y));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Hidden without the Round Timer addon (remaining < 0). Minutes and seconds are separate cells, so the
	//! colon stays on the center line of the count column.
	protected void UpdateTimer(RK29_KitManager mgr)
	{
		if (!m_wTimerCell || !m_wTimerMin || !m_wTimerSec)
			return;

		int remaining = mgr.Phase().GetRemainingSeconds();
		if (remaining < 0)
		{
			m_wTimerCell.SetVisible(false);
			return;
		}

		int m = remaining / 60;
		int s = remaining % 60;
		m_wTimerMin.SetText(string.Format("%1:", m));
		if (s < 10)
			m_wTimerSec.SetText(string.Format("0%1", s));
		else
			m_wTimerSec.SetText(s.ToString());

		Color c = Color.White;
		if (remaining < 10)
			c = UIColors.WARNING;
		else if (remaining < 30)
			c = UIColors.SLIGHT_WARNING;
		m_wTimerMin.SetColor(c);
		m_wTimerSec.SetColor(c);

		m_wTimerCell.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	protected void EnsureWidgets()
	{
		if (m_wRoot)
			return;

		// missing for a world's first ticks; the next Tick tries again
		SCR_HUDManagerComponent hud = GetGame().GetHUDManager();
		if (!hud)
			return;

		m_wRoot = hud.CreateLayout(HUD_LAYOUT, EHudLayers.LOW);
		if (!m_wRoot)
		{
			if (!s_bLayoutWarned)
				Print("[RK29] HUD layout failed to load - retrying each tick", LogLevel.WARNING);
			s_bLayoutWarned = true;
			return;
		}
		m_wBand   = m_wRoot.FindAnyWidget("HudBand");
		if (m_wBand)
			m_fBandTopY = FrameSlot.GetPosY(m_wBand);
		m_wRows   = m_wRoot.FindAnyWidget("HudRows");
		m_wTitle  = TextWidget.Cast(m_wRoot.FindAnyWidget("HudTitle"));
		m_wTimerCell = m_wRoot.FindAnyWidget("HudTimerCell");
		m_wTimerMin  = TextWidget.Cast(m_wRoot.FindAnyWidget("HudTimerMin"));
		m_wTimerSec  = TextWidget.Cast(m_wRoot.FindAnyWidget("HudTimerSec"));
		m_wFooterRow = m_wRoot.FindAnyWidget("HudFooterRow");
		m_wHeaderRow = m_wRoot.FindAnyWidget("HudHeaderRow");
		BuildHeaderRow();
	}

	//------------------------------------------------------------------------------------------------
	//! The layout's top edge (420) clears vanilla's VoN list with two speakers: chat 300, selected channel
	//! 40, 32 per speaker. A third overlaps by choice. A table too tall for the space moves up over VoN
	//! instead of losing rows. A height of zero means not laid out yet; the next tick places it.
	protected void PlaceBand()
	{
		if (!m_wBand)
			return;

		WorkspaceWidget ws = GetGame().GetWorkspace();
		float bandW, bandH, rootW, rootH;
		m_wBand.GetScreenSize(bandW, bandH);
		m_wRoot.GetScreenSize(rootW, rootH);
		if (bandH <= 0 || rootH <= 0)
			return;

		float y = ws.DPIUnscale(rootH) - ws.DPIUnscale(bandH) - BAND_BOTTOM_MARGIN;
		if (y > m_fBandTopY)
			y = m_fBandTopY;
		if (y < 0)
			y = 0;

		FrameSlot.SetPosY(m_wBand, y);
	}

	//------------------------------------------------------------------------------------------------
	//! The row layout, so the header icons line up with the columns.
	protected void BuildHeaderRow()
	{
		if (!m_wHeaderRow)
			return;

		WorkspaceWidget ws = GetGame().GetWorkspace();
		Widget header = ws.CreateWidgets(RK29_MenuRowKit.ROW_LAYOUT, m_wHeaderRow);
		if (!header)
			return;

		SizeLayoutWidget headerSize = SizeLayoutWidget.Cast(header);
		if (headerSize)
			headerSize.SetHeightOverride(HEADER_ROW_HEIGHT);

		Widget headerIcon = header.FindAnyWidget("RowIcon");
		if (headerIcon)
			headerIcon.SetVisible(false);
		Widget headerBase = header.FindAnyWidget("RowBase");
		if (headerBase)
			headerBase.SetVisible(false);

		TextWidget headerName = TextWidget.Cast(header.FindAnyWidget("RowName"));
		if (headerName)
			headerName.SetText("");

		Widget magIcon = header.FindAnyWidget("RowMagIcon");
		if (magIcon)
			magIcon.SetVisible(true);

		Widget aliveIcon = header.FindAnyWidget("RowAliveIcon");
		if (aliveIcon)
			aliveIcon.SetVisible(true);

		Widget aliveText = header.FindAnyWidget("RowValue");
		if (aliveText)
			aliveText.SetVisible(false);
	}

	//------------------------------------------------------------------------------------------------
	protected void SubscribeCounts()
	{
		if (m_bSubscribed)
			return;
		SCR_GameModeEditor gm = SCR_GameModeEditor.Cast(GetGame().GetGameMode());
		if (!gm)
			return;
		gm.RK29_GetOnCountsChanged().Insert(Rebuild);
		m_bSubscribed = true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Unsubscribe()
	{
		if (!m_bSubscribed)
			return;

		SCR_GameModeEditor gm = SCR_GameModeEditor.Cast(GetGame().GetGameMode());
		if (gm)
			gm.RK29_GetOnCountsChanged().Remove(Rebuild);

		m_bSubscribed = false;
	}

	//------------------------------------------------------------------------------------------------
	//! Kits with the same label share a row.
	protected void Rebuild()
	{
		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		SCR_GameModeEditor gm = SCR_GameModeEditor.Cast(GetGame().GetGameMode());
		if (!mgr || !gm || !m_wRoot || !m_wRows || !m_wRoot.IsVisible())
			return;

		string factionKey = RK29_KitHud.LocalFactionKey();
		if (factionKey == "")
		{
			if (!s_bHiddenReported)
			{
				s_bHiddenReported = true;
				RK29_Log.Trace("[RK29] HUD hidden - local player has no faction yet");
			}
			m_wRoot.SetVisible(false);
			m_bRowsPainted = false;
			m_sPaintedFactionKey = "";
			return;
		}

		RK29_WidgetUtil.ClearChildren(m_wRows);

		if (m_wTitle)
			m_wTitle.SetText(factionKey + " - KITS FIELDED");

		WorkspaceWidget ws = GetGame().GetWorkspace();
		int totalAlive = 0;
		int totalMag = 0;

		array<ref RK29_HudLine> lines = {};
		foreach (RK29_Kit kit : mgr.Kits().OfSide(factionKey))
		{
			RK29_HudLine line = LineOf(lines, kit);
			int kitAlive = gm.RK29_GetAliveCount(kit.m_iIndex);
			int kitMag = gm.RK29_GetMagnifiedCount(kit.m_iIndex);
			line.m_iAlive += kitAlive;
			line.m_iMagnified += kitMag;
			totalAlive += kitAlive;
			totalMag += kitMag;
		}

		if (m_wHeaderRow)
		{
			Widget headMagIcon = m_wHeaderRow.FindAnyWidget("RowMagIcon");
			if (headMagIcon)
				headMagIcon.SetVisible(totalMag > 0);
		}

		foreach (RK29_HudLine line : lines)
		{
			if (line.m_iAlive == 0)
				continue;

			Widget row = StampRow(ws, m_wRows, line.m_Kit.Label(), line.m_iAlive, line.m_iMagnified);
			if (!row)
				continue;

			ImageWidget icon = ImageWidget.Cast(row.FindAnyWidget("RowIcon"));
			if (icon)
				RK29_KitHud.SetKitIcon(line.m_Kit, icon);
		}

		StampFooterRow(ws, totalAlive, totalMag);
		m_bRowsPainted = true;
		m_sPaintedFactionKey = factionKey;
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_HudLine LineOf(notnull array<ref RK29_HudLine> lines, notnull RK29_Kit kit)
	{
		foreach (RK29_HudLine line : lines)
		{
			if (line.m_Kit.Label() == kit.Label())
				return line;
		}

		RK29_HudLine added = new RK29_HudLine();
		added.m_Kit = kit;
		lines.Insert(added);
		return added;
	}

	//------------------------------------------------------------------------------------------------
	protected Widget StampRow(WorkspaceWidget ws, Widget parent, string label, int alive,
		int magnified)
	{
		Widget row = ws.CreateWidgets(RK29_MenuRowKit.ROW_LAYOUT, parent);
		if (!row)
			return null;

		RK29_WidgetUtil.SetText(row, "RowName", label);
		RK29_WidgetUtil.SetText(row, "RowValue", alive.ToString());

		TextWidget magValue = TextWidget.Cast(row.FindAnyWidget("RowMagValue"));
		if (magValue)
		{
			magValue.SetText(magnified.ToString());
			magValue.SetVisible(magnified > 0);
		}

		return row;
	}

	//------------------------------------------------------------------------------------------------
	protected void StampFooterRow(WorkspaceWidget ws, int totalAlive, int totalMag)
	{
		if (!m_wFooterRow)
			return;

		RK29_WidgetUtil.ClearChildren(m_wFooterRow);

		Widget totals = StampRow(ws, m_wFooterRow, "Total", totalAlive, totalMag);
		if (!totals)
			return;

		// keeps the icon's space, so "Total" lines up with the names. Opacity, because a hidden widget leaves
		// the layout and an ImageWidget without a texture draws white
		Widget totalIcon = totals.FindAnyWidget("RowIcon");
		if (totalIcon)
			totalIcon.SetOpacity(0);

		Widget totalBase = totals.FindAnyWidget("RowBase");
		if (totalBase)
			totalBase.SetVisible(false);
	}

	//------------------------------------------------------------------------------------------------
	protected static string LocalFactionKey()
	{
		Faction f = SCR_FactionManager.SGetLocalPlayerFaction();

		// unreliable on clients, so ask the controlled entity
		if (!f)
		{
			PlayerController pc = GetGame().GetPlayerController();
			if (pc)
			{
				IEntity body = pc.GetControlledEntity();
				if (body)
				{
					FactionAffiliationComponent fac = FactionAffiliationComponent.Cast(body.FindComponent(FactionAffiliationComponent));
					if (fac)
						f = fac.GetAffiliatedFaction();
				}
			}
		}

		if (!f)
			return "";
		return f.GetFactionKey();
	}

	//------------------------------------------------------------------------------------------------
	static void SetKitIcon(notnull RK29_Kit kit, ImageWidget icon)
	{
		SCR_UIInfo info = kit.m_Standard.m_UIInfo;
		if (!info)
		{
			icon.SetVisible(false);
			return;
		}
		icon.SetVisible(info.SetIconTo(icon));
	}
}
