//------------------------------------------------------------------------------------------------
//! The player's saved kits, at the end of the info band: the Standard row, a row for each, and the box that
//! saves the kit on screen. Which row is lit is worked out from the picks, so a changed count unlights it.
//------------------------------------------------------------------------------------------------
class RK29_StaleKit
{
	int m_iCount;
	string m_sSections;
}

//------------------------------------------------------------------------------------------------
class RK29_MenuSavedKits : RK29_MenuPanel
{
	protected static const ResourceName PRESET_ROW_LAYOUT = "{AB29C0FFEEB22500}UI/KitSystem/RK29_PresetRow.layout";
	protected static const string PRESETS_HEADER = "SAVED KITS";

	//! Kept as these lines, so each has to fit RK29_HoverTip.TIP_CHARS_PER_LINE.
	protected static const string PRESETS_HINT = "Left-click a kit to select it."
		+ "\nRight-click for more options."
		+ "\nDrag to reorder the list.";
	protected static const string PRESET_STANDARD_LABEL = "Standard";
	protected static const string PRESET_OLD_FORMAT_SUFFIX = " (old format)";
	protected static const string PRESET_STALE_SUFFIX = " (outdated)";
	protected static const string QUICKBAR_REFUSED_TITLE = "Can't save quick bar";
	protected static const string QUICKBAR_REMOVED_TITLE = "Quick bar removed";

	//! Ink, not a plate: an outdated kit still loads, and an amber plate means picked.
	protected static const ref Color PRESET_STALE_INK = new Color(0.761, 0.386, 0.08, 1.0);

	protected ref RK29_PresetMenu m_RowMenu = new RK29_PresetMenu();
	protected ref RK29_PresetDrag m_Drag = new RK29_PresetDrag();

	//! The rows in list order; emptied with the widgets.
	protected ref array<string> m_aNames = {};
	protected ref array<Widget> m_aAnchors = {};

	//! "<kit>|<name>" last chosen. Only settles which row lights when several hold the same picks.
	protected string m_sChosen;

	//! "<kit>|<picks>" -> what changed since: each answer builds an offer, and the band is stamped again on
	//! every pick.
	protected ref map<string, ref RK29_StaleKit> m_mStale = new map<string, ref RK29_StaleKit>();
	protected bool m_bRebuildOwed;

	//------------------------------------------------------------------------------------------------
	void Init(notnull RK29_LoadoutMenu menu, Widget root)
	{
		Bind(menu);
		m_RowMenu.Init(this, root);
		m_Drag.Init(this, root);
	}

	//------------------------------------------------------------------------------------------------
	void Release()
	{
		GetGame().GetCallqueue().Remove(RebuildNow);
		m_bRebuildOwed = false;

		m_RowMenu.Teardown();
		m_Drag.Teardown();
		ForgetRows();
		m_mStale.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! Before the rows go: the open menu hangs under one, and a drag has faded one.
	void LetGo()
	{
		m_bRebuildOwed = false;
		m_RowMenu.Close();
		m_Drag.Cancel();
	}

	//------------------------------------------------------------------------------------------------
	override void ForgetRows()
	{
		super.ForgetRows();
		m_aNames.Clear();
		m_aAnchors.Clear();
	}

	//------------------------------------------------------------------------------------------------
	void Build(notnull Widget column, notnull RK29_Kit kit)
	{
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!store)
			return;

		array<RK29_KitPreset> presets = {};
		store.PresetsFor(kit.m_sName, presets);

		string wire = m_Edit.Wire();
		RK29_KitPreset lit = MatchOf(kit, presets, wire);

		Tip(RK29_MenuRowKit.StampHeader(column, PRESETS_HEADER), PRESETS_HINT, false, true);
		StampStandardRow(column, !lit && wire == m_Edit.StandardWire());
		foreach (RK29_KitPreset preset : presets)
		{
			if (preset)
				StampPresetRow(column, preset, preset == lit);
		}
		StampSaveRow(column);
	}

	//------------------------------------------------------------------------------------------------
	//! The saved kit holding exactly these picks: the one chosen last where several do, else the first.
	protected RK29_KitPreset MatchOf(notnull RK29_Kit kit, notnull array<RK29_KitPreset> presets, string wire)
	{
		RK29_KitPreset first = null;
		foreach (RK29_KitPreset preset : presets)
		{
			if (!preset || preset.m_sPicks != wire)
				continue;
			if (KeyOf(kit, preset.m_sName) == m_sChosen)
				return preset;
			if (!first)
				first = preset;
		}
		return first;
	}

	//------------------------------------------------------------------------------------------------
	//! The saved kit chosen last if it holds exactly these picks, "" otherwise. An apply restores its quick bar.
	string ChosenName(string wire)
	{
		RK29_Kit kit = m_Edit.Kit();
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!kit || !store)
			return "";

		array<RK29_KitPreset> presets = {};
		store.PresetsFor(kit.m_sName, presets);
		RK29_KitPreset match = MatchOf(kit, presets, wire);
		if (match && KeyOf(kit, match.m_sName) == m_sChosen)
			return match.m_sName;
		return "";
	}

	//------------------------------------------------------------------------------------------------
	protected static string KeyOf(notnull RK29_Kit kit, string name)
	{
		return kit.m_sName + "|" + name;
	}

	//------------------------------------------------------------------------------------------------
	//! The kit at its defaults: the menu's only reset.
	protected void StampStandardRow(notnull Widget column, bool lit)
	{
		Widget row = GetGame().GetWorkspace().CreateWidgets(PRESET_ROW_LAYOUT, column);
		if (!row)
			return;

		RK29_WidgetUtil.SetText(row, "RowName", PRESET_STANDARD_LABEL);
		Light(row, lit);
		Tip(row.FindAnyWidget("RowButton"), "Reset to the authored defaults.");
		Attach(row, "RowButton", RK29_EMenuRowKind.PRESET_STANDARD, null, true);
	}

	//------------------------------------------------------------------------------------------------
	//! An outdated kit is amber and still loads, as today's config answers it. One in an old format does not,
	//! and says so on the row: a row that ignores a click has to say why.
	protected void StampPresetRow(notnull Widget column, notnull RK29_KitPreset preset, bool lit)
	{
		Widget row = GetGame().GetWorkspace().CreateWidgets(PRESET_ROW_LAYOUT, column);
		if (!row)
			return;

		m_aNames.Insert(preset.m_sName);
		m_aAnchors.Insert(row);

		Light(row, lit);

		bool loadable = RK29_KitPresetStorage.CanLoad(preset);
		RK29_StaleKit stale = null;
		if (loadable)
			stale = StaleOf(preset);

		string label = preset.m_sName;
		if (!loadable)
			label += PRESET_OLD_FORMAT_SUFFIX;
		else if (stale)
			label += PRESET_STALE_SUFFIX;

		TextWidget name = TextWidget.Cast(row.FindAnyWidget("RowName"));
		if (name)
		{
			name.SetText(label);

			if (!loadable)
				name.SetOpacity(RK29_MenuRowKit.LOADED_DIM);
			else if (stale)
				name.SetColor(PRESET_STALE_INK);
		}

		string sections;
		if (stale)
			sections = stale.m_sSections;
		Tip(row.FindAnyWidget("RowButton"), RK29_MenuWords.PresetTipOf(loadable, sections), false, stale != null);

		RK29_MenuRowRef stamped = new RK29_MenuRowRef();
		stamped.m_sSavedKit = preset.m_sName;
		Attach(row, "RowButton", RK29_EMenuRowKind.PRESET_ROW, stamped, true);
	}

	//------------------------------------------------------------------------------------------------
	//! The same layout with its name box shown instead. The hint in it is the layout's: text set here would be
	//! saved as a name.
	protected void StampSaveRow(notnull Widget column)
	{
		Widget row = GetGame().GetWorkspace().CreateWidgets(PRESET_ROW_LAYOUT, column);
		if (!row)
			return;

		Widget button = row.FindAnyWidget("RowButton");
		if (button)
			button.SetVisible(false);

		EditBoxWidget edit = EditBoxWidget.Cast(row.FindAnyWidget("RowNameEdit"));
		if (!edit)
			return;

		edit.SetVisible(true);
		AttachEdit(edit, RK29_KitPresetStorage.MAX_NAME_LENGTH, null, true);
	}

	//------------------------------------------------------------------------------------------------
	//! What today's config would answer differently, null for nothing.
	protected RK29_StaleKit StaleOf(notnull RK29_KitPreset preset)
	{
		RK29_Kit kit = m_Edit.Kit();
		if (!kit)
			return null;

		string key = KeyOf(kit, preset.m_sPicks);
		RK29_StaleKit stale;
		if (!m_mStale.Find(key, stale))
		{
			RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
			array<ref RK29_ResolvedGroup> changed = {};
			int gone;
			stale = new RK29_StaleKit();
			stale.m_iCount = RK29_SavedPicks.ChangedCount(kit.m_SideKit, setup, preset.m_sPicks, changed, gone);
			if (stale.m_iCount < 0)
				return null;

			if (stale.m_iCount > 0)
				stale.m_sSections = RK29_MenuWords.ChangedSectionsOf(changed, gone, setup);
			m_mStale.Set(key, stale);
		}

		if (stale.m_iCount == 0)
			return null;
		return stale;
	}

	//============================================================================================
	// Rebuilding
	//============================================================================================
	//------------------------------------------------------------------------------------------------
	//! Next frame, for a change made inside an event of one of the rows.
	protected void QueueRebuild()
	{
		GetGame().GetCallqueue().Remove(RebuildNow);
		GetGame().GetCallqueue().CallLater(RebuildNow, 0, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void RebuildNow()
	{
		if (IsTornDown())
			return;

		if (m_RowMenu.IsOpen())
			m_bRebuildOwed = true;
		else
			m_Menu.Info().BuildInfoPanel();
	}

	//------------------------------------------------------------------------------------------------
	void OnRowMenuClosed()
	{
		if (IsTornDown() || !m_bRebuildOwed)
			return;

		m_bRebuildOwed = false;
		QueueRebuild();
	}

	//------------------------------------------------------------------------------------------------
	//! Whether a back press was spent on the open row menu.
	bool TookBack()
	{
		return m_RowMenu.Close() || m_RowMenu.TookBack();
	}

	//------------------------------------------------------------------------------------------------
	void HideTip()
	{
		m_Menu.HoverTip().HideHoverTip();
	}

	//============================================================================================
	// Clicks
	//============================================================================================
	//------------------------------------------------------------------------------------------------
	override protected void OnRowClicked(RK29_EMenuRowKind kind, RK29_MenuRowRef stamped, int button)
	{
		switch (kind)
		{
			case RK29_EMenuRowKind.PRESET_STANDARD:
				// no menu to open, and the right button must not throw the picks away
				if (button != MouseState.RIGHT)
					LoadStandard();
				break;

			case RK29_EMenuRowKind.PRESET_ROW:
				if (stamped)
					OnPresetClicked(stamped.m_sSavedKit, button);
				break;

			case RK29_EMenuRowKind.PRESET_MENU_OVERWRITE: Overwrite(m_RowMenu.Take()); break;
			case RK29_EMenuRowKind.PRESET_MENU_DELETE: Delete(m_RowMenu.Take()); break;
			case RK29_EMenuRowKind.PRESET_MENU_QUICKBAR_SAVE: SaveQuickBar(m_RowMenu.Take()); break;
			case RK29_EMenuRowKind.PRESET_MENU_QUICKBAR_CLEAR: ClearQuickBar(m_RowMenu.Take()); break;
		}
	}

	//------------------------------------------------------------------------------------------------
	override void OnRowPressed(RK29_MenuRowRef stamped)
	{
		if (stamped)
			m_Drag.Press(m_aNames.Find(stamped.m_sSavedKit), stamped.m_sSavedKit);
	}

	//------------------------------------------------------------------------------------------------
	override void OnRowReleased(RK29_MenuRowRef stamped)
	{
		if (stamped)
			m_Drag.Release();
	}

	//------------------------------------------------------------------------------------------------
	protected void LoadStandard()
	{
		if (m_Edit.Wire() == m_Edit.StandardWire())
			return;

		m_Edit.LoadWire("");
		m_Menu.AfterPickChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! Only the left button asks the drag whether the click was its own: one that moved a row raises no click,
	//! so its mark is still standing at the next press, and only a left press clears it.
	protected void OnPresetClicked(string name, int button)
	{
		if (button == MouseState.LEFT && m_Drag.TookClick())
			return;

		if (button == MouseState.RIGHT)
			OpenRowMenu(name);
		else
			LoadPreset(name);
	}

	//------------------------------------------------------------------------------------------------
	//! No question asked: the changes it replaces are one click to lose and one saved kit to keep.
	protected void LoadPreset(string name)
	{
		RK29_Kit kit = m_Edit.Kit();
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!kit || !store)
			return;

		RK29_KitPreset preset = store.Find(kit.m_sName, name);
		if (!preset)
			return;

		if (!RK29_KitPresetStorage.CanLoad(preset))
		{
			Print(string.Format("[RK29] loadout menu: preset '%1' is picks format %2 and this"
				+ " build reads %3 - not loaded", name, preset.m_iFormat,
				RK29_KitPresetStorage.PICKS_FORMAT), LogLevel.NORMAL);
			return;
		}

		string chosen = KeyOf(kit, name);
		bool moved = chosen != m_sChosen;
		m_sChosen = chosen;

		// already on screen: at most the lit row changes, to the other of two that hold the same picks
		if (m_Edit.Wire() == preset.m_sPicks)
		{
			if (moved)
				m_Menu.Info().BuildInfoPanel();
			return;
		}

		m_Edit.LoadWire(preset.m_sPicks);
		m_Menu.AfterPickChanged();
	}

	//------------------------------------------------------------------------------------------------
	protected void OpenRowMenu(string name)
	{
		int at = m_aNames.Find(name);
		RK29_Kit kit = m_Edit.Kit();
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (at < 0 || !kit || !store)
			return;

		bool hasBar = store.QuickBarOf(kit.m_sName, name) != "";
		bool canSaveBar = RK29_QuickBar.SaveableBody() != null
			&& RK29_KitPresetStorage.CanLoad(store.Find(kit.m_sName, name));
		m_RowMenu.Open(m_aAnchors[at], name, canSaveBar, hasBar);
	}

	//------------------------------------------------------------------------------------------------
	//! The rows in list order, for the drag to measure the cursor against.
	array<Widget> Anchors()
	{
		return m_aAnchors;
	}

	//------------------------------------------------------------------------------------------------
	void OnDropped(string name, int place)
	{
		RK29_Kit kit = m_Edit.Kit();
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!kit || !store || !store.Reorder(kit.m_sName, name, place))
			return;

		RK29_Log.Trace(string.Format("[RK29] loadout menu: moved preset '%1' of %2 to position %3",
			name, kit.m_sName, place));
		QueueRebuild();
	}

	//============================================================================================
	// Saving
	//============================================================================================
	//------------------------------------------------------------------------------------------------
	override void OnTyped(notnull EditBoxWidget edit, RK29_MenuRowRef stamped)
	{
		string name = edit.GetText();
		name = name.Trim();
		if (name == "" || !SaveAs(name))
			return;

		RK29_MenuEditHandler.Write(edit, "");
		QueueRebuild();
	}

	//------------------------------------------------------------------------------------------------
	protected void Overwrite(string name)
	{
		if (name != "" && SaveAs(name))
			m_Menu.Info().BuildInfoPanel();
	}

	//------------------------------------------------------------------------------------------------
	//! The kit on screen under this name, as an apply would send it.
	protected bool SaveAs(string name)
	{
		RK29_Kit kit = m_Edit.Kit();
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!kit || !store)
			return false;

		string wire = m_Edit.Wire();
		if (!WireSavable(name, wire))
			return false;

		if (!store.Save(kit.m_sName, name, wire))
		{
			Print(string.Format("[RK29] loadout menu: preset '%1' was not saved - %2 already"
				+ " holds %3 presets", name, kit.m_sName, RK29_KitPresetStorage.MAX_PER_KIT), LogLevel.NORMAL);
			return false;
		}

		RK29_Log.Trace(string.Format("[RK29] loadout menu: saved preset '%1' of %2 picks='%3'",
			name, kit.m_sName, wire));
		RememberSavedAsWorn(kit, name, wire);

		// a refusal on screen can be about the picks this name held before
		m_Menu.HideApplyError();
		RecheckQuickBar(kit, name);
		m_sChosen = KeyOf(kit, name);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The server would refuse a list this long, so it could only ever load as the defaults.
	protected bool WireSavable(string name, string wire)
	{
		if (RK29_ChoicePicks.WireFits(wire))
			return true;

		Print(string.Format("[RK29] loadout menu: kit '%1' was not saved - its %2-char list is over"
			+ " the wire caps (%3 chars / %4 picks)", name, wire.Length(),
			RK29_ChoicePicks.WIRE_MAX_CHARS, RK29_ChoicePicks.WIRE_MAX_PICKS), LogLevel.WARNING);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Saving the kit already worn makes that name the one a new session starts with; the apply came before
	//! the name and could not say so. A worn wire of "" is the server's own default kit.
	protected void RememberSavedAsWorn(notnull RK29_Kit kit, string name, string wire)
	{
		if (RK29_LocalStash.Kit() != kit.m_sName)
			return;

		string worn = RK29_LocalStash.Picks();
		if (worn == "")
			worn = m_Edit.StandardWire();
		if (worn != wire)
			return;

		RK29_KitLastUsedStore store = RK29_KitLastUsedStore.GetInstance();
		if (store)
			store.MarkPreset(kit.m_sName, name);
	}

	//------------------------------------------------------------------------------------------------
	protected void Delete(string name)
	{
		RK29_Kit kit = m_Edit.Kit();
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (name == "" || !kit || !store || !store.Delete(kit.m_sName, name))
			return;

		RK29_Log.Trace(string.Format("[RK29] loadout menu: deleted preset '%1' of %2", name, kit.m_sName));

		// a refusal on screen can name it
		m_Menu.HideApplyError();
		m_Menu.Info().BuildInfoPanel();
	}

	//============================================================================================
	// Quick bar
	//============================================================================================
	//------------------------------------------------------------------------------------------------
	//! Keys 6 to 0 of the body worn now, onto any saved kit that carries every item on them.
	protected void SaveQuickBar(string name)
	{
		RK29_Kit kit = m_Edit.Kit();
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (name == "" || !kit || !store)
			return;

		RK29_KitPreset preset = store.Find(kit.m_sName, name);
		if (!RK29_KitPresetStorage.CanLoad(preset))
			return;

		// whatever an earlier press refused is about a save this one replaces
		m_Menu.HideApplyError();

		// the item is hidden without a body when the menu OPENS; the body can die before the click
		IEntity body = RK29_QuickBar.SaveableBody();
		array<ResourceName> bar = {};
		if (!body || !RK29_QuickBar.Capture(body, bar))
		{
			array<string> noBody = {"Spawn in first - the bar is read", "from the body you are wearing."};
			RefuseQuickBar(noBody);
			return;
		}

		array<ResourceName> missing = {};
		if (!RK29_QuickBar.MissingFrom(kit.m_sName, preset.m_sPicks, bar, missing))
		{
			Print(string.Format("[RK29] loadout menu: quick bar not saved to '%1' - the kit did not"
				+ " resolve", name), LogLevel.WARNING);
			array<string> unread = {"This kit could not be read."};
			RefuseQuickBar(unread);
			return;
		}

		if (!missing.IsEmpty())
		{
			array<string> lines = {};
			RK29_MenuWords.DroppedLines(missing, lines);
			lines.InsertAt("Not in " + name + ":", 0);
			RefuseQuickBar(lines);
			return;
		}

		string value = RK29_QuickBar.Encode(bar);
		if (!store.SetQuickBar(kit.m_sName, name, value))
			return;

		// the button's own click is not authored, so a refusal plays only the fail sound
		SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.CLICK);
		RK29_Log.Trace(string.Format("[RK29] loadout menu: saved quick bar of preset '%1' of %2 qs=%3",
			name, kit.m_sName, value));
	}

	//------------------------------------------------------------------------------------------------
	//! Saving over a kit keeps its bar. One the new picks no longer carry would fail on every spawn, so it is
	//! dropped here and the band says why.
	protected void RecheckQuickBar(notnull RK29_Kit kit, string name)
	{
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!store)
			return;

		string value = store.QuickBarOf(kit.m_sName, name);
		array<string> guids = {};
		if (value == "" || !RK29_QuickBar.Decode(value, guids))
			return;

		RK29_KitPreset preset = store.Find(kit.m_sName, name);
		if (!preset)
			return;

		array<ResourceName> bar = {};
		foreach (string guid : guids)
			bar.Insert(guid);

		array<ResourceName> missing = {};
		if (!RK29_QuickBar.MissingFrom(kit.m_sName, preset.m_sPicks, bar, missing)
			|| missing.IsEmpty())
			return;

		if (!store.SetQuickBar(kit.m_sName, name, ""))
			return;

		RK29_Log.Trace(string.Format("[RK29] loadout menu: dropped the quick bar of preset '%1' of %2"
			+ " - its new picks no longer carry qs=%3", name, kit.m_sName, value));

		array<string> lines = {};
		RK29_MenuWords.DroppedLines(missing, lines);
		lines.InsertAt("No longer in " + name + ":", 0);
		m_Menu.ShowRefusal(QUICKBAR_REMOVED_TITLE, lines);
	}

	//------------------------------------------------------------------------------------------------
	protected void RefuseQuickBar(notnull array<string> lines)
	{
		m_Menu.ShowRefusal(QUICKBAR_REFUSED_TITLE, lines);
		SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.ACTION_FAILED);
	}

	//------------------------------------------------------------------------------------------------
	//! Back to vanilla's own bar at spawn.
	protected void ClearQuickBar(string name)
	{
		if (name == "")
			return;

		m_Menu.HideApplyError();

		RK29_Kit kit = m_Edit.Kit();
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!kit || !store || !store.SetQuickBar(kit.m_sName, name, ""))
			return;

		RK29_Log.Trace(string.Format("[RK29] loadout menu: cleared quick bar of preset '%1' of %2",
			name, kit.m_sName));
	}
}
