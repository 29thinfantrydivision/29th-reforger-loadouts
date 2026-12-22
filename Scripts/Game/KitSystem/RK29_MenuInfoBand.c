//------------------------------------------------------------------------------------------------
//! The right-hand band: weight, traits and saved kits. The only column that is about the player as
//! well as the kit, and the only one holding a store of its own - the preset staleness cache.
//------------------------------------------------------------------------------------------------
class RK29_MenuInfoBand
{
	//! The info band's trait row. It carries no authored tooltip: the vanilla one is unusable here,
	//! the menu's own hover tip says what a trait does - see RK29_HoverTipHandler.
	protected static const ResourceName TRAIT_ROW_LAYOUT = "{AB29C0FFEEB22300}UI/KitSystem/RK29_TraitRow.layout";

	//! The info band's saved kits row. One layout, two modes: StampPresetRow shows the name and
	//! hides the edit box, StampSavePresetRow the reverse.
	protected static const ResourceName PRESET_ROW_LAYOUT = "{AB29C0FFEEB22500}UI/KitSystem/RK29_PresetRow.layout";
	protected static const string TRAITS_HEADER = "TRAITS";
	protected static const string WEIGHT_HEADER = "WEIGHT";
	protected static const string PRESETS_HEADER = "SAVED KITS";

	//! What a saved kit answers to, said once on the caption rather than on every row: the rows
	//! stay silent while nothing is wrong with them, and none of these three has anything on the
	//! row to advertise it.
	//!
	//! Authored as its own lines, which AttachHoverTip is asked to keep - and keeping them means
	//! NOT wrapping them, so each one has to fit RK29_HoverTip.TIP_CHARS_PER_LINE by hand. A
	//! longer line runs past the panel and is clipped at the right edge; these are 30, 29 and 25.
	protected static const string PRESETS_HINT = "Left-click a kit to select it."
		+ "\nRight-click for more options."
		+ "\nDrag to reorder the list.";
	protected static const string PRESET_STANDARD_LABEL = "Standard";

	//! A preset written in a picks dialect this build does not speak. Said on the row and not only
	//! in the tip: such a row does nothing when clicked, and that reads as broken.
	protected static const string PRESET_OLD_FORMAT_SUFFIX = " (old format)";
	protected static const string PRESET_STALE_SUFFIX = " (outdated)";

	//! The refusal band's title when the worn quick bar names something the target kit lacks.
	protected static const string QUICKBAR_REFUSED_TITLE = "Can't save quick bar";

	//! The band's title when an overwrite leaves the saved quick bar naming something the kit lacks.
	protected static const string QUICKBAR_REMOVED_TITLE = "Quick bar removed";

	//! Amber ink, and deliberately neither a dim nor a plate: a filled amber row is this menu's
	//! "current selection", and an outdated preset is still perfectly loadable - it wants a warning.
	protected static const ref Color PRESET_STALE_INK = new Color(0.761, 0.386, 0.08, 1.0);

	//! The kit-info band. Rebuilt on a pick as well as on a kit change, because weight reads the
	//! picks - see BuildInfoPanel.
	protected Widget m_wColInfo;

	//! The preset name each stamped preset row stands for, in stamp order; the Standard row and the
	//! save row deliberately take no place in it - see PushPresetRow.
	protected ref array<string> m_aPresetRows = {};

	//! "<kit>|<name>" of the preset the player last put on screen, and ONLY a tie-break: which
	//! row lights is still computed from the picks, so nudging a count after a load still lights
	//! nothing. It settles the case the wire cannot - several presets holding the SAME picks, which
	//! is what saving a loaded kit under a second name produces - where matching alone pointed at
	//! whichever was saved first and clicking any of the others appeared to do nothing.
	//! Keyed by kit as well as name: two kits may both hold a preset called "AT loadout".
	protected string m_sChosenPreset;

	//! The widget the context menu hangs under, one per booked preset row and in the same order.
	//! Held so the glyph and a right-click anywhere on the row can both put the panel in one place
	//! without walking back up from whatever was pressed. Weak handles into the stamped tree: they
	//! are cleared and refilled by the same rebuild that frees the rows.
	protected ref array<Widget> m_aPresetAnchors = {};
	protected ref array<ref RK29_LoadoutRowHandler> m_aInfoHandlers = {};

	//! Preset wire under a kit -> its changed count and the tip naming the changed sections.
	//! Cached: each answer builds a whole offer, and the band restamps on every stepper click.
	protected ref map<string, int> m_mPresetStaleCache = new map<string, int>();
	protected ref map<string, string> m_mPresetStaleTips = new map<string, string>();
	protected ref array<ref RK29_HoverTipHandler> m_aInfoTipHandlers = {};
	protected bool m_bRebuildOwed;

	//! Not a ref: the menu owns this panel, and a reference back would be an unfreeable cycle.
	protected RK29_LoadoutMenu m_Menu;

	//------------------------------------------------------------------------------------------------
	void Init(RK29_LoadoutMenu menu, Widget colInfo)
	{
		m_Menu = menu;
		m_wColInfo = colInfo;
	}

	//------------------------------------------------------------------------------------------------
	//! The deferred rebuild is armed in this class and taken back in this class - see
	//! OnPresetNameCommitted; the menu's teardown calls this and nothing else removes it.
	void Release()
	{
		GetGame().GetCallqueue().Remove(BuildInfoPanelDeferred);
		m_bRebuildOwed = false;

		m_aInfoHandlers.Clear();
		m_aInfoTipHandlers.Clear();
		m_aPresetRows.Clear();
		m_aPresetAnchors.Clear();
		m_mPresetStaleCache.Clear();
		m_mPresetStaleTips.Clear();

		m_wColInfo = null;
	}

	//============================================================================================
	// Kit info
	//============================================================================================
	//------------------------------------------------------------------------------------------------
	//! The band on the right of the columns: weight, then traits, then saved kits. Weight is the sum
	//! of the current picks, so the whole band is rebuilt from AfterPickChanged as well as on a kit
	//! change, and it leads so it does not ride below a trait list of varying length. Each section
	//! stamps nothing when it has nothing to say, header included.
	void BuildInfoPanel()
	{
		if (!m_wColInfo)
			return;

		m_bRebuildOwed = false;

		// both hold preset rows this rebuild is about to free: the context menu is anchored to one,
		// and a drag in flight has faded one and hit-tests the cursor against all of them
		m_Menu.PresetMenu().Close();
		m_Menu.PresetDrag().Cancel();

		m_Menu.HoverTip().HideHoverTip();
		RK29_WidgetUtil.ClearChildren(m_wColInfo);
		m_aInfoTipHandlers.Clear();
		m_aInfoHandlers.Clear();
		m_aPresetRows.Clear();
		m_aPresetAnchors.Clear();

		RK29_SideKit sideKit = m_Menu.CurrentKit();
		if (!sideKit)
			return;

		// Weight first: it pins the one number that moves on every pick to the top of the band, where it
		// stands in the same place on every kit
		BuildWeightSection();

		RK29_KitStruct kit = m_Menu.PreviewKit();
		if (kit && kit.m_aTraits)
			BuildTraitSection(kit);

		// Last, and below traits: the only section about the player rather than the kit, and the only one
		// that grows - a band whose top half moved would put weight somewhere new on every save
		BuildPresetSection(sideKit);
	}

	//------------------------------------------------------------------------------------------------
	//! What the kit weighs, as one plain row; stated, never asked. It is a measurement, not a sum:
	//! pricing each prefab and adding the buckets up got flares, the M72 family and the radios wrong.
	//! RK29_KitWeight.LiveTotal asks the dressed preview body vanilla's own
	//! GetTotalWeightOfAllStorages. Order is load-bearing: the body must already wear the current
	//! picks. No body means no row, header included; reading low by one item's mass is a dress fault.
	protected void BuildWeightSection()
	{
		float total = RK29_KitWeight.LiveTotal(m_Menu.Mannequin().Body());
		if (total < 0)
			return;

		RK29_MenuRowKit.StampHeader(m_wColInfo, WEIGHT_HEADER);

		Widget row = GetGame().GetWorkspace().CreateWidgets(RK29_MenuRowKit.ROW_LAYOUT, m_wColInfo);
		if (!row)
			return;

		RK29_MenuRowKit.TrimRowColumns(row);
		RK29_WidgetUtil.SetText(row, "RowName", RK29_KitWeight.WeightLabel(total));

		// the number is what fits; anything the dress could not place is not in it, so the row goes
		// red and names the overflow until the picks fit again
		array<ResourceName> dropped = m_Menu.Mannequin().Dropped();
		if (!dropped || dropped.IsEmpty())
			return;

		TextWidget name = TextWidget.Cast(row.FindAnyWidget("RowName"));
		if (name)
			name.SetColor(UIColors.WARNING);
		// one item per line as authored: a long round name must not be cut by the tip's budget
		m_Menu.HoverTip().AttachHoverTip(row, OverflowTipOf(dropped), m_aInfoTipHandlers, false, true);
	}

	//------------------------------------------------------------------------------------------------
	//! "Does not fit:" then one "2x Bandage" line per item name, in drop order.
	protected static string OverflowTipOf(notnull array<ResourceName> dropped)
	{
		array<string> lines = {};
		RK29_MenuRowKit.DroppedLines(dropped, lines);

		string text = "Does not fit:";
		foreach (string line : lines)
			text += "\n" + line;
		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! NONE is the enum's "unset" rather than a qualification, so it is counted out before the header
	//! is stamped: a kit whose only entry is NONE has no traits to caption.
	protected void BuildTraitSection(notnull RK29_KitStruct kit)
	{
		array<RK29_ETrait> shown = {};
		foreach (RK29_ETrait trait : kit.m_aTraits)
		{
			if (trait != RK29_ETrait.NONE && !shown.Contains(trait))
				shown.Insert(trait);
		}

		if (shown.IsEmpty())
			return;

		RK29_MenuRowKit.StampHeader(m_wColInfo, TRAITS_HEADER);

		foreach (RK29_ETrait entry : shown)
			StampTraitRow(entry);
	}

	//------------------------------------------------------------------------------------------------
	//! One trait, stated and never asked - no click handler, no bookkeeping slot. What it carries is
	//! hover text saying what the qualification does, the one thing the name alone cannot say. The
	//! tip hangs on the row's own button, the deepest widget the cursor answers with here.
	protected void StampTraitRow(RK29_ETrait trait)
	{
		Widget row = GetGame().GetWorkspace().CreateWidgets(TRAIT_ROW_LAYOUT, m_wColInfo);
		if (!row)
			return;

		RK29_WidgetUtil.SetText(row, "RowName", RK29_MenuRowKit.TraitNameOf(trait));

		// a trait this menu has no words for yet still gets a tip naming itself - a hover answered with
		// nothing reads as text that failed to load
		string description = RK29_MenuRowKit.TraitDescOf(trait);
		if (description == "")
			description = RK29_MenuRowKit.TraitNameOf(trait);

		Widget button = row.FindAnyWidget("RowButton");
		if (!button)
			button = row;
		m_Menu.HoverTip().AttachHoverTip(button, description, m_aInfoTipHandlers);

		ResourceName texture = RK29_MenuRowKit.TraitIconOf(trait);
		if (texture == ResourceName.Empty)
			return;

		ImageWidget icon = ImageWidget.Cast(row.FindAnyWidget("RowIcon"));
		if (!icon)
			return;

		// a texture that failed to load must leave RowIcon hidden rather than show a blank square -
		// SCR_FactionPlayerList makes the same pair of moves on its own icons
		icon.SetVisible(icon.LoadImageTexture(0, texture));
	}

	//============================================================================================
	// Saved kits
	//============================================================================================
	//------------------------------------------------------------------------------------------------
	//! The player's own pick sets for the open kit: the Standard row that puts the authored
	//! defaults back, one row per saved preset, and the name box that saves what is on screen.
	//! Stamped on every BuildInfoPanel, not only on a kit change, and that is not waste: which row
	//! is highlighted is computed, never remembered - a row lights when the string it stands for is
	//! the kit's full wire (StandardWire for Standard), so nudging a count after a load lights nothing.
	//! An outdated kit never lights once loaded: what loads is not what it holds.
	//! Stamped even when the store holds nothing - the Standard row and the name box are what an
	//! empty section is for.
	protected void BuildPresetSection(notnull RK29_SideKit sideKit)
	{
		if (sideKit.m_sKitName == "")
			return;

		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!store)
			return;

		string currentWire = m_Menu.CurrentWire();

		array<RK29_KitPreset> presets = {};
		store.PresetsFor(sideKit.m_sKitName, presets);

		// Exactly one row lights, and which one is computed from the picks - not remembered - so a
		// count nudged after a load lights nothing. Two rows CAN hold the same wire, though: a kit
		// saved while the kit stood at its defaults holds StandardWire, Standard's own condition,
		// and saving a loaded kit under a second name makes an exact twin. Pointing at both says
		// nothing, so: a saved kit outranks Standard, the kit the player actually chose outranks its
		// twins (m_sChosenPreset), the first match stands in when they have chosen none of them, and
		// Standard lights only when nothing saved claims the wire.
		int lit = -1;
		foreach (int i, RK29_KitPreset candidate : presets)
		{
			if (!candidate || candidate.m_sPicks != currentWire)
				continue;

			// the first match is only the fallback now: it is the right answer when the player has
			// not chosen among equals, and the wrong one the moment they have
			if (lit < 0)
				lit = i;

			if (ChosenKey(sideKit, candidate.m_sName) == m_sChosenPreset)
			{
				lit = i;
				break;
			}
		}

		// the caption answers the cursor where the rows cannot: a healthy kit is silent, and two of
		// the three things it answers to have nothing on the row to advertise them
		Widget caption = RK29_MenuRowKit.StampHeader(m_wColInfo, PRESETS_HEADER);
		if (caption)
			m_Menu.HoverTip().AttachHoverTip(caption, PRESETS_HINT, m_aInfoTipHandlers, false, true);

		StampStandardRow(currentWire == m_Menu.StandardWire(sideKit) && lit < 0);

		foreach (int i, RK29_KitPreset preset : presets)
		{
			if (preset)
				StampPresetRow(preset, i == lit);
		}

		StampSavePresetRow();
	}

	//------------------------------------------------------------------------------------------------
	//! The kit as the config authors it, always first and never deletable. Clicking it throws the
	//! session's picks for this kit away, which is this menu's only reset to default. Lit is the
	//! caller's answer: the kit is standard and no saved kit claims the same wire.
	//! It takes no place in the preset book, so its handler carries the index 0 and nothing reads it.
	protected void StampStandardRow(bool lit)
	{
		Widget row = GetGame().GetWorkspace().CreateWidgets(PRESET_ROW_LAYOUT, m_wColInfo);
		if (!row)
			return;

		RK29_WidgetUtil.SetText(row, "RowName", PRESET_STANDARD_LABEL);
		m_Menu.SetPlateToggled(row, "RowButton", "RowBg", lit);

		Widget button = row.FindAnyWidget("RowButton");
		if (button)
			m_Menu.HoverTip().AttachHoverTip(button, "Reset to the authored defaults.", m_aInfoTipHandlers);

		// the click path, not the ordinary one: this row throws the session's picks away, and the
		// right button has to be refused here rather than be the press that silently does it
		m_Menu.AttachClickHandler(row, "RowButton", RK29_EMenuRowKind.PRESET_STANDARD, 0,
			m_aInfoHandlers);
	}

	//------------------------------------------------------------------------------------------------
	//! One saved preset: its name, what is wrong with it, and the glyph that opens its menu. A left
	//! click on the row loads it; the glyph and a right click both open the overwrite/delete menu,
	//! which is why the row carries a mouse probe. Whether it is lit is the caller's answer.
	//! - Healthy - plain white, no suffix, no tip.
	//! - Outdated - amber name and "(outdated)", the tip names the changed sections. It still loads:
	//!   survivors apply and the rest degrade as a stale wire does (DropBlockedPicks).
	//! - Old format - a dialect this build does not speak, so the click does nothing. Dimmed and
	//!   named on the row, because a row that ignores a click has to say why; delete still works.
	protected void StampPresetRow(notnull RK29_KitPreset preset, bool lit)
	{
		Widget row = GetGame().GetWorkspace().CreateWidgets(PRESET_ROW_LAYOUT, m_wColInfo);
		if (!row)
			return;

		int index = PushPresetRow(preset.m_sName, row);

		m_Menu.SetPlateToggled(row, "RowButton", "RowBg", lit);

		bool loadable = RK29_KitPresetStorage.CanLoad(preset);
		int stale = 0;
		string sections;
		if (loadable)
			stale = PresetStaleCount(preset, sections);

		string label = preset.m_sName;
		if (!loadable)
			label += PRESET_OLD_FORMAT_SUFFIX;
		else if (stale > 0)
			label += PRESET_STALE_SUFFIX;

		TextWidget name = TextWidget.Cast(row.FindAnyWidget("RowName"));
		if (name)
		{
			name.SetText(label);

			if (!loadable)
				name.SetOpacity(RK29_MenuRowKit.LOADED_DIM);
			else if (stale > 0)
				name.SetColor(PRESET_STALE_INK);
		}

		Widget button = row.FindAnyWidget("RowButton");
		if (button)
			m_Menu.HoverTip().AttachHoverTip(button, RK29_MenuRowKit.PresetTipOf(loadable, sections),
				m_aInfoTipHandlers, false, stale > 0);

		// the loading click is attached whatever the state: an old-format row answers it with a log line
		// in OnPresetClicked rather than being a row the cursor silently passes over. The click path,
		// because the left button loads, the right one opens the row's menu, and a hold drags it
		m_Menu.AttachClickHandler(row, "RowButton", RK29_EMenuRowKind.PRESET_ROW, index,
			m_aInfoHandlers);
	}

	//------------------------------------------------------------------------------------------------
	//! The name box that saves what is on screen: the same layout as the rows above, in its other
	//! mode - the name's button hidden whole (an empty Fill button would still take the width) and
	//! the edit box revealed. What the row says is the box's own placeholder, authored in the layout
	//! as vanilla does it (UI/layouts/Editor/Saving/Save_New.layout:59), and the only way that
	//! works: text set in is text the commit would save as a name. Its one write is CapEditLength's
	//! guarded truncate.
	protected void StampSavePresetRow()
	{
		Widget row = GetGame().GetWorkspace().CreateWidgets(PRESET_ROW_LAYOUT, m_wColInfo);
		if (!row)
			return;

		Widget button = row.FindAnyWidget("RowButton");
		if (button)
			button.SetVisible(false);

		EditBoxWidget edit = EditBoxWidget.Cast(row.FindAnyWidget("RowNameEdit"));
		if (!edit)
			return;

		edit.SetVisible(true);

		// PRESET_SAVE_EDIT is routed on commit only - enter, or the box losing focus - the same
		// discipline the count box keeps. The index is unread: the box names no preset, it makes one.
		m_Menu.AttachHandler(row, "RowNameEdit", RK29_EMenuRowKind.PRESET_SAVE_EDIT, 0, m_aInfoHandlers);
	}

	//------------------------------------------------------------------------------------------------
	//! Books one stamped preset row and answers the index its handlers must carry - the same
	//! invariant as PushDetailRow. Both of a preset row's handlers, the load click and the menu
	//! glyph, carry this one index. The Standard row and the save row book nothing: neither stands
	//! for a preset. The anchor is the row root, not its content line: the drag fades the anchor to
	//! say which row is in the air, and RowBg - the amber plate that says a row is the loaded kit -
	//! is a SIBLING of RowLine, so fading the line left a dragged selection reading as fully lit
	//! with its own ghost beside it. The root covers plate and content together.
	protected int PushPresetRow(string name, notnull Widget row)
	{
		m_aPresetRows.Insert(name);
		m_aPresetAnchors.Insert(row);
		return m_aPresetRows.Count() - 1;
	}

	//------------------------------------------------------------------------------------------------
	//! "" for an index this section no longer has - a click routed from a handler whose row the
	//! rebuild has already freed. Every consumer goes through this, so the test is written once.
	protected string PresetName(int index)
	{
		if (index < 0 || index >= m_aPresetRows.Count())
			return "";

		return m_aPresetRows[index];
	}

	//------------------------------------------------------------------------------------------------
	//! The tie-break key for one preset of one kit. "" for a kit with no name, which can
	//! never equal a stored key - so a half-built kit ties nothing rather than tying everything.
	protected static string ChosenKey(RK29_SideKit sideKit, string name)
	{
		if (!sideKit || sideKit.m_sKitName == "" || name == "")
			return "";

		return sideKit.m_sKitName + "|" + name;
	}

	//------------------------------------------------------------------------------------------------
	//! null for an index this section no longer has, on the same terms as PresetName; the two arrays
	//! are filled and cleared together, so one answering means the other does.
	Widget PresetAnchor(int index)
	{
		if (index < 0 || index >= m_aPresetAnchors.Count())
			return null;

		return m_aPresetAnchors[index];
	}

	//------------------------------------------------------------------------------------------------
	//! The booked rows themselves, in list order - what RK29_PresetDrag hit-tests the cursor
	//! against and hangs its drop line on. Handed out live rather than copied: the drag reads it
	//! every tick, and a rebuild has to be able to empty it under one in flight.
	array<Widget> PresetAnchors()
	{
		return m_aPresetAnchors;
	}

	//------------------------------------------------------------------------------------------------
	//! The name a booked row stands for, for a caller that has an index and needs the name that
	//! outlives it.
	string PresetNameAt(int index)
	{
		return PresetName(index);
	}

	//------------------------------------------------------------------------------------------------
	//! How many of a preset's picks today's config would answer differently, without loading it -
	//! RK29_SavedPicks.ChangedCount, the one comparison that decides the row. outSections is the
	//! changed sections one per line for the tip, "" when nothing changed. No answer (no setup) reads
	//! as unchanged rather than guessed at, and is not cached.
	protected int PresetStaleCount(notnull RK29_KitPreset preset, out string outSections)
	{
		outSections = "";

		RK29_SideKit sideKit = m_Menu.CurrentKit();
		if (!sideKit)
			return 0;

		string cacheKey = sideKit.m_sKitName + "|" + preset.m_sPicks;
		int known;
		if (m_mPresetStaleCache.Find(cacheKey, known))
		{
			m_mPresetStaleTips.Find(cacheKey, outSections);
			return known;
		}

		RK29_KitSetup setup = RK29_MenuRowKit.Setup();
		array<ref RK29_ResolvedGroup> changed = {};
		int gone;
		int counted = RK29_SavedPicks.ChangedCount(sideKit, setup, preset.m_sPicks, changed, gone);
		if (counted < 0)
			return 0;

		if (counted > 0)
			outSections = RK29_MenuRowKit.ChangedSectionsOf(changed, gone, setup);

		m_mPresetStaleCache.Set(cacheKey, counted);
		m_mPresetStaleTips.Set(cacheKey, outSections);
		return counted;
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildInfoPanelDeferred()
	{
		if (m_Menu.IsTornDown())
			return;

		if (m_Menu.PresetMenu().IsOpen())
		{
			m_bRebuildOwed = true;
			return;
		}

		BuildInfoPanel();
	}

	//------------------------------------------------------------------------------------------------
	void OnPresetMenuClosed()
	{
		if (!m_bRebuildOwed)
			return;

		m_bRebuildOwed = false;
		GetGame().GetCallqueue().Remove(BuildInfoPanelDeferred);
		GetGame().GetCallqueue().CallLater(BuildInfoPanelDeferred, 0, false);
	}

	//------------------------------------------------------------------------------------------------
	//! The Standard row: the session's picks for this kit are thrown away and the authored defaults
	//! come back. A fresh array and not a cleared one - the array parked in s_mSavedPicks under a
	//! kit the player may switch back to must not be emptied out from under it. The empty set is
	//! parked in its turn, deliberately: a reset the menu forgot the moment it closed would not be a
	//! reset.
	void OnPresetStandardClicked()
	{
		// already standing at the authored defaults - StandardWire IS that condition - so there is
		// nothing to throw away and no reason to re-dress the soldier to reach the kit they wear
		if (m_Menu.CurrentWire() == m_Menu.StandardWire(m_Menu.CurrentKit()))
			return;

		m_Menu.SetPicks(new array<ref RK29_ChoicePick>());
		m_Menu.AfterPickChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! A preset row: its picks replace this kit's session picks wholesale. An outdated kit loads
	//! as today's config answers it - DropBlockedPicks, see PresetStaleCount. No confirmation
	//! dialog, and the unapplied edits it overwrites are a real cost, spent knowingly: a dialog would
	//! tax every load to save the occasional misclick, which Standard and the other presets undo
	//! anyway. A dialect this build cannot read does nothing but log.
	void OnPresetClicked(int index)
	{
		string name = PresetName(index);
		if (name == "")
			return;

		RK29_SideKit sideKit = m_Menu.CurrentKit();
		if (!sideKit)
			return;

		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!store)
			return;

		RK29_KitPreset preset = store.Find(sideKit.m_sKitName, name);
		if (!preset)
			return;

		if (!RK29_KitPresetStorage.CanLoad(preset))
		{
			Print(string.Format("[RK29] loadout menu: preset '%1' is picks format %2 and this"
				+ " build reads %3 - not loaded", name, preset.m_iFormat,
				RK29_KitPresetStorage.PICKS_FORMAT), LogLevel.NORMAL);
			return;
		}

		string chosen = ChosenKey(sideKit, name);

		// Already wearing it. Parsing the wire back would rebuild the offer, re-dress the mannequin
		// and restamp all three columns to arrive exactly where it started - and the dress alone is
		// the ~14 ms of it. The comparison is sound because both sides are full expanded lists and
		// the live picks have already been through DropBlockedPicks.
		if (m_Menu.CurrentWire() == preset.m_sPicks)
		{
			// but the plate can still have to move: twins share a wire, so clicking the other one
			// changes which row is chosen without changing a single pick. The band alone, no dress.
			if (m_sChosenPreset == chosen)
				return;

			m_sChosenPreset = chosen;
			BuildInfoPanel();
			return;
		}

		// set before the rebuild, which is inside AfterPickChanged: the row that lights is chosen
		// in there, and this is what tells it which of several identical wires the player meant
		m_sChosenPreset = chosen;

		m_Menu.SetPicks(new array<ref RK29_ChoicePick>());
		RK29_ChoicePicks.ParsePicks(preset.m_sPicks, m_Menu.Picks());
		m_Menu.AfterPickChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! The row's glyph, and a right-click anywhere on the row, both land here: the overwrite/delete
	//! menu, hung under that row. Opened by name rather than by index - the menu outlives the
	//! rebuild that would invalidate the index, and by then only the name still says which preset.
	void OpenPresetMenu(int index)
	{
		string name = PresetName(index);
		if (name == "")
			return;

		// the quick bar items: Save/Update only with a body of our own to read the keys from, Clear
		// only when there is something to clear
		bool canSaveBar;
		bool hasBar;
		RK29_SideKit sideKit = m_Menu.CurrentKit();
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (sideKit && store)
		{
			hasBar = store.QuickBarOf(sideKit.m_sKitName, name) != "";
			canSaveBar = RK29_QuickBar.SaveableBody() != null
				&& RK29_KitPresetStorage.CanLoad(store.Find(sideKit.m_sKitName, name));
		}

		m_Menu.PresetMenu().Open(PresetAnchor(index), name, canSaveBar, hasBar);
	}

	//------------------------------------------------------------------------------------------------
	//! The saved kit the player last chose that holds exactly these picks, "" when none does - the
	//! same tie-break the lit row takes, so applying a twin restores THAT twin's quick bar.
	string ChosenPresetName(RK29_SideKit sideKit, string wire)
	{
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!sideKit || !store)
			return "";

		array<RK29_KitPreset> presets = {};
		store.PresetsFor(sideKit.m_sKitName, presets);
		foreach (RK29_KitPreset preset : presets)
		{
			if (preset && preset.m_sPicks == wire && ChosenKey(sideKit, preset.m_sName) == m_sChosenPreset)
				return preset.m_sName;
		}

		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! A dragged row let go over a new place in the list. The store persists the new order itself,
	//! so only the band is restamped: nothing about the picks moved, and which row is lit is
	//! computed from the picks rather than remembered, so the highlight follows the row it belongs
	//! to without being told.
	void OnPresetDropped(string name, int newPos)
	{
		if (name == "")
			return;

		RK29_SideKit sideKit = m_Menu.CurrentKit();
		if (!sideKit)
			return;

		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!store || !store.Reorder(sideKit.m_sKitName, name, newPos))
			return;

		RK29_Log.Trace(string.Format("[RK29] loadout menu: moved preset '%1' of %2 to position %3",
			name, sideKit.m_sKitName, newPos));

		// Next frame, for the reason OnPresetNameCommitted defers its own: the rebuild frees every
		// preset row, and this one runs inside a mouse-up dispatch that is not finished with them.
		// A release raises button-up on the widget under the cursor AND on the widget the press
		// began on (ScriptedWidgetEventHandler.OnMouseButtonUp), which for a completed drag are two
		// different rows - so a synchronous rebuild frees the second one before it is dispatched to.
		GetGame().GetCallqueue().CallLater(BuildInfoPanelDeferred, 0, false);
	}

	//------------------------------------------------------------------------------------------------
	//! The open menu's Overwrite: the named preset is saved over with the picks on screen, keeping
	//! its name and its place in the list - see RK29_KitPresetStorage.Save. The name is taken before
	//! the close, which clears it. No confirmation, for the reason OnPresetClicked states: the row
	//! it overwrites is one click from being saved again.
	void OnPresetMenuOverwrite()
	{
		RK29_PresetMenu menu = m_Menu.PresetMenu();
		string name = menu.Target();
		menu.Close();
		if (name == "")
			return;

		RK29_SideKit sideKit = m_Menu.CurrentKit();
		if (!sideKit)
			return;

		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!store)
			return;

		string wire = m_Menu.CurrentWire();
		if (!WireSavable(name, wire) || !store.Save(sideKit.m_sKitName, name, wire))
			return;

		RK29_Log.Trace(string.Format("[RK29] loadout menu: overwrote preset '%1' of %2 picks='%3'",
			name, sideKit.m_sKitName, wire));
		RememberSavedAsWorn(sideKit, name, wire);
		// a refusal on screen can be about this preset's old picks
		m_Menu.HideApplyError();
		RecheckQuickBar(sideKit, name);
		m_sChosenPreset = ChosenKey(sideKit, name);
		BuildInfoPanel();
	}

	//------------------------------------------------------------------------------------------------
	//! The open menu's Delete. The store persists the removal itself, so only the band is restamped:
	//! nothing about the picks moved, so the columns, the offer and the mannequin are all still
	//! right.
	void OnPresetMenuDelete()
	{
		RK29_PresetMenu menu = m_Menu.PresetMenu();
		string name = menu.Target();
		menu.Close();
		if (name == "")
			return;

		RK29_SideKit sideKit = m_Menu.CurrentKit();
		if (!sideKit)
			return;

		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!store || !store.Delete(sideKit.m_sKitName, name))
			return;

		RK29_Log.Trace(string.Format("[RK29] loadout menu: deleted preset '%1' of %2", name,
			sideKit.m_sKitName));
		// a refusal on screen can name the preset just deleted
		m_Menu.HideApplyError();
		BuildInfoPanel();
	}

	//------------------------------------------------------------------------------------------------
	//! The open menu's Save/Update Quick Bar: keys 6-0 of the body worn now, onto the named saved kit,
	//! provided that kit carries every item on them. Any kit, not only the one worn - the check is
	//! what makes that safe. The menu hides the item without a body of our own; refused here as well,
	//! whatever got it pressed. Nothing to restamp: no row shows the bar.
	void OnPresetMenuSaveQuickBar()
	{
		RK29_PresetMenu menu = m_Menu.PresetMenu();
		string name = menu.Target();
		menu.Close();
		if (name == "")
			return;

		RK29_SideKit sideKit = m_Menu.CurrentKit();
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!sideKit || !store)
			return;

		RK29_KitPreset preset = store.Find(sideKit.m_sKitName, name);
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
		if (!RK29_QuickBar.MissingFrom(sideKit.m_sKitName, preset.m_sPicks, bar, missing))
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
			RK29_MenuRowKit.DroppedLines(missing, lines);
			lines.InsertAt("Not in " + name + ":", 0);
			RefuseQuickBar(lines);
			return;
		}

		string value = RK29_QuickBar.Encode(bar);
		if (!store.SetQuickBar(sideKit.m_sKitName, name, value))
			return;

		// the button's own click is not authored, so a refusal plays only the fail sound
		SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.CLICK);
		RK29_Log.Trace(string.Format("[RK29] loadout menu: saved quick bar of preset '%1' of %2 qs=%3",
			name, sideKit.m_sKitName, value));
	}

	//------------------------------------------------------------------------------------------------
	//! A saved kit's picks just changed under its saved quick bar (Save keeps the bar on an
	//! overwrite). A bar the new picks no longer carry is dropped and the band says why: kept, it
	//! would fail and notify on every spawn in that kit (RK29_QuickBarRestore.GiveUp).
	protected void RecheckQuickBar(notnull RK29_SideKit sideKit, string name)
	{
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!store)
			return;

		string value = store.QuickBarOf(sideKit.m_sKitName, name);
		array<string> guids = {};
		if (value == "" || !RK29_QuickBar.Decode(value, guids))
			return;

		RK29_KitPreset preset = store.Find(sideKit.m_sKitName, name);
		if (!preset)
			return;

		array<ResourceName> bar = {};
		foreach (string guid : guids)
			bar.Insert(guid);

		array<ResourceName> missing = {};
		if (!RK29_QuickBar.MissingFrom(sideKit.m_sKitName, preset.m_sPicks, bar, missing)
			|| missing.IsEmpty())
			return;

		if (!store.SetQuickBar(sideKit.m_sKitName, name, ""))
			return;

		RK29_Log.Trace(string.Format("[RK29] loadout menu: dropped the quick bar of preset '%1' of %2"
			+ " - its new picks no longer carry qs=%3", name, sideKit.m_sKitName, value));

		array<string> lines = {};
		RK29_MenuRowKit.DroppedLines(missing, lines);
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
	//! The open menu's Clear Quick Bar: the kit goes back to vanilla's own bar at spawn.
	void OnPresetMenuClearQuickBar()
	{
		RK29_PresetMenu menu = m_Menu.PresetMenu();
		string name = menu.Target();
		menu.Close();
		if (name == "")
			return;

		m_Menu.HideApplyError();

		RK29_SideKit sideKit = m_Menu.CurrentKit();
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!sideKit || !store || !store.SetQuickBar(sideKit.m_sKitName, name, ""))
			return;

		RK29_Log.Trace(string.Format("[RK29] loadout menu: cleared quick bar of preset '%1' of %2",
			name, sideKit.m_sKitName));
	}

	//------------------------------------------------------------------------------------------------
	//! A name typed into the save row and committed. The picks saved are CurrentWire, the very call
	//! Confirm sends to the server, so what a preset holds and what an apply would send are the same
	//! string by construction. An empty or blank commit is a no-op. A refusal from the store - the
	//! per-kit cap is the only one that can reach here - leaves the typed name standing in the box
	//! rather than rebuilding, which does not cost the player their typing.
	void OnPresetNameCommitted(Widget w)
	{
		EditBoxWidget edit = EditBoxWidget.Cast(w);
		if (!edit)
			return;

		string typed = edit.GetText();
		typed = typed.Trim();
		if (typed == "")
			return;

		RK29_SideKit sideKit = m_Menu.CurrentKit();
		if (!sideKit)
			return;

		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!store)
			return;

		string wire = m_Menu.CurrentWire();
		if (!WireSavable(typed, wire))
			return;

		if (!store.Save(sideKit.m_sKitName, typed, wire))
		{
			Print(string.Format("[RK29] loadout menu: preset '%1' was not saved - %2 already"
				+ " holds %3 presets", typed, sideKit.m_sKitName,
				RK29_KitPresetStorage.MAX_PER_KIT), LogLevel.NORMAL);
			return;
		}

		RK29_Log.Trace(string.Format("[RK29] loadout menu: saved preset '%1' of %2 picks='%3'",
			typed, sideKit.m_sKitName, wire));

		m_Menu.Detail().GuardedSetText(edit, "");
		RememberSavedAsWorn(sideKit, typed, wire);
		// a refusal on screen can be about the old picks of the preset this name overwrote
		m_Menu.HideApplyError();
		RecheckQuickBar(sideKit, typed);

		// the kit just saved is the one on screen, and it is saved from picks some OTHER preset may
		// already hold - without this the new row is stamped dark while its older twin keeps the
		// plate. The typed name is the stored name: the box caps its own length at MAX_NAME_LENGTH,
		// so Save's cap cannot shorten it further and only the trim can move it.
		m_sChosenPreset = ChosenKey(sideKit, typed);
		// next frame - see RK29_LoadoutMenu.AfterPickChangedDeferred: the rebuild destroys this box
		GetGame().GetCallqueue().CallLater(BuildInfoPanelDeferred, 0, false);
	}

	//------------------------------------------------------------------------------------------------
	//! A list the server would refuse whole cannot be saved either: loading it back could only ever
	//! apply the defaults. Said in the log, as the store's own refusals are.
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
	//! Picks saved under a name while the body already wears exactly them: that name is what the kit
	//! is seeded from next session. The apply's own record cannot cover this order of doing it -
	//! building a kit, applying it and THEN saving it - because at the moment the apply was confirmed
	//! the picks matched no saved kit and the record was cleared. What the SERVER applied is the test,
	//! not what is on screen: an edited kit saved under a name is a kit the player has not worn.
	//!
	//! A worn wire of "" is the server's own default seed, which is the Standard kit.
	protected void RememberSavedAsWorn(notnull RK29_SideKit sideKit, string name, string wire)
	{
		if (sideKit.m_sKitName == "" || RK29_LocalStash.Kit() != sideKit.m_sKitName)
			return;

		string worn = RK29_LocalStash.Picks();
		if (worn == "")
			worn = m_Menu.StandardWire(sideKit);
		if (worn != wire)
			return;

		RK29_KitLastUsedStore store = RK29_KitLastUsedStore.GetInstance();
		if (store)
			store.MarkPreset(sideKit.m_sKitName, name);
	}
}
