//------------------------------------------------------------------------------------------------
//! The player's saved kits, at the end of the info band: the Standard row, a row for each, and the box that
//! saves the kit on screen. The lit row is worked out from the picks, so a changed count unlights it.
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
	protected static const string PRESET_TAGS_SUFFIX = " (rules changed)";
	protected static const string QUICKBAR_REFUSED_TITLE = "Can't save quick bar";
	protected static const string QUICKBAR_REMOVED_TITLE = "Quick bar removed";
	protected static const string SAVE_REFUSED_TITLE = "Can't save kit";

	//! Longer than a click, from the press that takes the focus to the release that acts.
	protected static const int SAVE_REFUSED_MS = 1000;

	//! Ink, not a plate: a changed kit still loads, and an amber plate means picked. A lit row keeps its own
	//! ink, since neither reads on that plate.
	protected static const ref Color PRESET_STALE_INK = new Color(0.761, 0.386, 0.08, 1.0);
	protected static const ref Color PRESET_TAGS_INK = new Color(0.16, 0.5, 0.78, 1.0);

	protected ref RK29_PresetMenu m_RowMenu = new RK29_PresetMenu();
	protected ref RK29_PresetDrag m_Drag = new RK29_PresetDrag();

	//! In list order; emptied with the widgets.
	protected ref array<string> m_aNames = {};
	protected ref array<Widget> m_aAnchors = {};

	//! "<kit>|<name>" last chosen. Only settles which row lights when several hold the same picks.
	protected string m_sChosen;

	protected bool m_bRebuildOwed;

	//! The name in the box that was turned away, "" for none, and when.
	protected string m_sRefusedName;
	protected int m_iRefusedAt;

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
	//! Where several load as these picks: the one chosen last, else the one remembered, else the first that
	//! holds them as they are, else the first.
	protected RK29_KitPreset MatchOf(notnull RK29_Kit kit, notnull array<RK29_KitPreset> presets, string wire)
	{
		string remembered = RK29_KitLastUsedStore.GetInstance().PresetOf(kit.m_sName);
		RK29_KitPreset worn = null;
		RK29_KitPreset first = null;
		foreach (RK29_KitPreset preset : presets)
		{
			if (!RK29_KitPresetStorage.LoadsAs(preset, wire))
				continue;
			if (KeyOf(kit, preset.m_sName) == m_sChosen)
				return preset;
			if (preset.m_sName == remembered)
				worn = preset;
			if (!first || (first.m_sPicks != wire && preset.m_sPicks == wire))
				first = preset;
		}
		if (worn)
			return worn;
		return first;
	}

	//------------------------------------------------------------------------------------------------
	//! The saved kit lit for these picks, "" for none. An apply restores its quick bar.
	string LitName(string wire)
	{
		RK29_Kit kit = m_Edit.Kit();
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!kit || !store)
			return "";

		array<RK29_KitPreset> presets = {};
		store.PresetsFor(kit.m_sName, presets);
		RK29_KitPreset match = MatchOf(kit, presets, wire);
		if (match)
			return match.m_sName;
		return "";
	}

	//------------------------------------------------------------------------------------------------
	protected static string KeyOf(notnull RK29_Kit kit, string name)
	{
		return kit.m_sName + "|" + name;
	}

	//------------------------------------------------------------------------------------------------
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
	//! An outdated kit still loads, as today's config answers it. One in an old format does not, and its row
	//! says so.
	protected void StampPresetRow(notnull Widget column, notnull RK29_KitPreset preset, bool lit)
	{
		Widget row = GetGame().GetWorkspace().CreateWidgets(PRESET_ROW_LAYOUT, column);
		if (!row)
			return;

		m_aNames.Insert(preset.m_sName);
		m_aAnchors.Insert(row);

		Light(row, lit);

		bool loadable = RK29_KitPresetStorage.CanLoad(preset);
		RK29_ESavedKitDiff kind = RK29_ESavedKitDiff.SAME;
		string sections;
		if (loadable)
			kind = DiffOf(preset, sections);

		string label = preset.m_sName;
		if (!loadable)
			label += PRESET_OLD_FORMAT_SUFFIX;
		else if (kind == RK29_ESavedKitDiff.CONFIG)
			label += PRESET_STALE_SUFFIX;
		else if (kind == RK29_ESavedKitDiff.TAGS)
			label += PRESET_TAGS_SUFFIX;

		TextWidget name = TextWidget.Cast(row.FindAnyWidget("RowName"));
		if (name)
		{
			name.SetText(label);

			if (!loadable)
				name.SetOpacity(RK29_MenuRowKit.LOADED_DIM);
			else if (kind == RK29_ESavedKitDiff.CONFIG && !lit)
				name.SetColor(PRESET_STALE_INK);
			else if (kind == RK29_ESavedKitDiff.TAGS && !lit)
				name.SetColor(PRESET_TAGS_INK);
		}

		Tip(row.FindAnyWidget("RowButton"), RK29_MenuWords.PresetTipOf(loadable, kind, sections), false,
			kind != RK29_ESavedKitDiff.SAME);

		RK29_MenuRowRef stamped = new RK29_MenuRowRef();
		stamped.m_sSavedKit = preset.m_sName;
		Attach(row, "RowButton", RK29_EMenuRowKind.PRESET_ROW, stamped, true);
	}

	//------------------------------------------------------------------------------------------------
	//! The preset row with its name box shown. The hint comes from the layout: text set here would be saved
	//! as a name.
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

		m_sRefusedName = "";
		edit.SetVisible(true);
		AttachEdit(edit, RK29_KitPresetStorage.MAX_NAME_LENGTH, null, true);
	}

	//------------------------------------------------------------------------------------------------
	protected RK29_ESavedKitDiff DiffOf(notnull RK29_KitPreset preset, out string sections)
	{
		sections = "";
		RK29_Kit kit = m_Edit.Kit();
		if (!kit)
			return RK29_ESavedKitDiff.SAME;

		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		RK29_SavedKitDiff diff = RK29_SavedPicks.DiffOf(kit.m_SideKit, setup, preset);
		if (!diff)
			return RK29_ESavedKitDiff.SAME;

		if (diff.m_eKind != RK29_ESavedKitDiff.SAME)
			sections = RK29_MenuWords.ChangedSectionsOf(diff.m_aChanged, diff.m_iGone, setup);
		return diff.m_eKind;
	}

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
	bool TookBack()
	{
		return m_RowMenu.Close() || m_RowMenu.TookBack();
	}

	//------------------------------------------------------------------------------------------------
	void HideTip()
	{
		m_Menu.HoverTip().HideHoverTip();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnRowClicked(RK29_EMenuRowKind kind, RK29_MenuRowRef stamped, int button)
	{
		switch (kind)
		{
			case RK29_EMenuRowKind.PRESET_STANDARD:
				// the right button must not throw the picks away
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
	protected void OnPresetClicked(string name, int button)
	{
		if (m_Drag.TookClick())
			return;

		if (button == MouseState.RIGHT)
			OpenRowMenu(name);
		else
			LoadPreset(name);
	}

	//------------------------------------------------------------------------------------------------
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

		// already on screen; at most the lit row changes, between two kits with the same picks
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

	//------------------------------------------------------------------------------------------------
	//! The box is at the foot of its column, where a long list puts it under the refusal.
	override void OnTyping()
	{
		m_Menu.HideApplyError();
	}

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
	protected bool SaveAs(string name)
	{
		RK29_Kit kit = m_Edit.Kit();
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!kit || !store)
			return false;

		string wire = m_Edit.Wire();
		if (!WireSavable(name, wire))
			return false;

		if (!store.Save(kit.m_sName, name, wire, m_Edit.TagsOff()))
		{
			RefuseSave(name, RK29_MenuWords.SaveRefusalOf(kit, store.IsReadOnly()));
			return false;
		}

		RK29_Log.Trace(string.Format("[RK29] loadout menu: saved preset '%1' of %2 picks='%3'",
			name, kit.m_sName, wire));
		RememberSavedAsWorn(kit, name, wire);

		// a refusal on screen may be about the picks this name held before
		m_Menu.HideApplyError();
		RecheckQuickBar(kit, name);
		m_sChosen = KeyOf(kit, name);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The server refuses a longer list, so the kit could only ever load as the defaults.
	protected bool WireSavable(string name, string wire)
	{
		if (RK29_ChoicePicks.WireFits(wire))
			return true;

		Print(string.Format("[RK29] loadout menu: kit '%1' was not saved - its %2-char list is over"
			+ " the wire caps (%3 chars / %4 picks)", name, wire.Length(),
			RK29_ChoicePicks.WIRE_MAX_CHARS, RK29_ChoicePicks.WIRE_MAX_PICKS), LogLevel.WARNING);
		RefuseSave(name, RK29_MenuWords.TOO_LARGE);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The name stays in the box and is tried again each time the box loses the focus: the sound is for the
	//! first time only.
	protected void RefuseSave(string name, string reason)
	{
		array<string> lines = {reason};
		m_Menu.ShowRefusal(SAVE_REFUSED_TITLE, lines);
		if (name == m_sRefusedName)
			return;

		m_sRefusedName = name;
		m_iRefusedAt = System.GetTickCount();
		SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.ACTION_FAILED);
	}

	//------------------------------------------------------------------------------------------------
	//! True for the rest of the click that took the focus from the box: what it lands on must not hide the
	//! reason, nor apply the kit and close the menu over it.
	bool JustRefusedSave()
	{
		return m_iRefusedAt != 0 && System.GetTickCount(m_iRefusedAt) < SAVE_REFUSED_MS;
	}

	//------------------------------------------------------------------------------------------------
	//! Saving the kit already worn makes that name the one a new session starts with: the apply came before
	//! the name. A worn wire of "" is the server's own default kit.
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

		m_Menu.HideApplyError();
		m_Menu.Info().BuildInfoPanel();
	}

	//------------------------------------------------------------------------------------------------
	//! Keys 6 to 0 of the body worn now, for any saved kit that carries every item on them.
	protected void SaveQuickBar(string name)
	{
		RK29_Kit kit = m_Edit.Kit();
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (name == "" || !kit || !store)
			return;

		RK29_KitPreset preset = store.Find(kit.m_sName, name);
		if (!RK29_KitPresetStorage.CanLoad(preset))
			return;

		m_Menu.HideApplyError();

		// the body can die after the row menu opened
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

		// the button has no click sound of its own, so a refusal plays only the fail sound
		SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.CLICK);
		RK29_Log.Trace(string.Format("[RK29] loadout menu: saved quick bar of preset '%1' of %2 qs=%3",
			name, kit.m_sName, value));
	}

	//------------------------------------------------------------------------------------------------
	//! Saving over a kit keeps its quick bar. One the new picks no longer carry would fail on every spawn, so
	//! it is removed and the player is told why.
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
