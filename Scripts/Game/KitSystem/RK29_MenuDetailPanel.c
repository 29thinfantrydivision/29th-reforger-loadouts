//------------------------------------------------------------------------------------------------
//! The detail band: the open tile's entries, as a weapon panel, an exclusive list or counted rows.
//! Holds three fold fields and the book indexing its stamped rows. The two writers are split by
//! question: the tile column decides which group is open, through SetOpenGroup,
//! SetSelectedWeaponGroup, ClearFold and ClearInnerFold; this panel decides how far it unfolds.
//------------------------------------------------------------------------------------------------
class RK29_MenuDetailPanel
{
	protected static const ResourceName COUNT_ROW_LAYOUT = "{AB29C0FFEEB21500}UI/KitSystem/RK29_CountRow.layout";
	protected static const ResourceName RUN_ROW_LAYOUT = "{AB29C0FFEEC2A000}UI/KitSystem/RK29_RunRow.layout";
	protected static const ResourceName ADD_ROW_LAYOUT = "{AB29C0FFEEC2A0A0}UI/KitSystem/RK29_AddRow.layout";
	protected static const ResourceName WARNING_IMAGESET = "{2EFEA2AF1F38E7F0}UI/Textures/Icons/icons_wrapperUI-64.imageset";
	protected static const string LOAD_ORDER_CAPTION = "Load order";
	protected static const string LOAD_ORDER_UNIFORM = "Uniform";
	protected static const string LOAD_ORDER_CUSTOM = "Custom";

	//! Typing convenience only - OnCountEdited clamps whatever is typed to the row's real bounds.
	static const int COUNT_EDIT_MAX_CHARS = 3;
	protected static const float BLOCKED_DIM = 0.35;

	//! An exclusion's note spells out a list of at most this many.
	protected static const int NAMED_IN_NOTE = 3;

	//! Puts badge guns after every RK29_EGunType.
	protected static const int BADGE_GUNS = 100;

	//! The layout's own grey: the seated row overwrites it with black and nothing else puts it back.
	protected static const ref Color LOADED_IDLE = UIColors.NEUTRAL_ACTIVE_STANDBY;

	//! The seated plate when the row it sits on issues NONE: the gun starts empty. Two ways in, and
	//! the plate cannot tell them apart - the player marked this row while it was empty, or every row
	//! feeding the chamber is at zero. Any other zero row loses the mark to a stocked one
	//! (RK29_LoadedChamber.SeatedLoadedEntry), so this paint always means the chamber is empty and not
	//! merely that this row is. See StampLoadedToggle.
	protected static const ref Color LOADED_EMPTY = UIColors.WARNING;
	protected static const string WEAPON_HEADER = "CHANGE WEAPON";

	//! No number in it on purpose: the glyph the tip panel draws after these words names the
	//! currency that ran out, matching the section caption and the cost tip.
	protected static const string TIP_EXCEEDS_ALLOWED = "Exceeds allowed";
	protected Widget m_wColDetail;
	protected ScrollLayoutWidget m_wDetailScroll;
	protected TextWidget m_wDetailTitle;
	protected Widget m_wDetailTitleBand;
	protected string m_sShownPanel;
	protected bool m_bScrollTopPending;

	//! Group id the detail pane is showing; "" = closed.
	protected string m_sOpenGroup;

	//! Weapon group the tile column is highlighting; "" = none. Its ammo and attachments are what
	//! the detail pane is then showing.
	protected string m_sSelectedWeaponGroup;

	//! While set, the weapon panel lists the weapon group's own entries instead of what the gun owns.
	protected bool m_bHostListOpen;

	//! Which of the gun's choice groups is unfolded; "" = all folded. One id and not a set: the panel
	//! asks one question at a time, so unfolding folds whatever was open, and ToggleHostList clears
	//! this for the same reason.
	protected string m_sOpenAttachmentGroup;
	protected ref array<ref RK29_MenuRowRef> m_aDetailRows = {};
	protected ref array<ref RK29_LoadoutRowHandler> m_aDetailHandlers = {};
	protected ref array<ref RK29_HoverTipHandler> m_aDetailTipHandlers = {};

	//! Up while the menu is writing into an edit box, read back through IsEditEcho as "this change is
	//! mine, ignore it". Raised by GuardedSetText and nowhere else - see there for the crash it
	//! answers. Two boxes are behind it: this panel's count boxes, and the info band's preset-name
	//! box, which RK29_LoadoutRowHandler routes through Detail().IsEditEcho and CapEditLength.
	protected bool m_bCountEditEcho;

	//! Not a ref: the menu owns this panel, and a reference back would be an unfreeable cycle.
	protected RK29_LoadoutMenu m_Menu;

	//------------------------------------------------------------------------------------------------
	void Init(RK29_LoadoutMenu menu, Widget colDetail, ScrollLayoutWidget detailScroll,
		TextWidget detailTitle, Widget titleBand)
	{
		m_Menu = menu;
		m_wColDetail = colDetail;
		m_wDetailScroll = detailScroll;
		m_wDetailTitle = detailTitle;
		m_wDetailTitleBand = titleBand;
	}

	//------------------------------------------------------------------------------------------------
	void Release()
	{
		GetGame().GetCallqueue().Remove(SettleDetailScroll);

		m_aDetailHandlers.Clear();
		m_aDetailTipHandlers.Clear();
		m_aDetailRows.Clear();

		m_wColDetail = null;
		m_wDetailScroll = null;
		m_wDetailTitle = null;
		m_wDetailTitleBand = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Which group the band is showing, and which weapon the tile column is highlighting. Both are
	//! the tile column's answer and reach here through the setters below; what this panel decides
	//! for itself is the two inner folds.
	string OpenGroup()
	{
		return m_sOpenGroup;
	}

	//------------------------------------------------------------------------------------------------
	void SetOpenGroup(string groupId)
	{
		m_sOpenGroup = groupId;
	}

	//------------------------------------------------------------------------------------------------
	string SelectedWeaponGroup()
	{
		return m_sSelectedWeaponGroup;
	}

	//------------------------------------------------------------------------------------------------
	void SetSelectedWeaponGroup(string groupId)
	{
		m_sSelectedWeaponGroup = groupId;
	}

	//------------------------------------------------------------------------------------------------
	//! Fold everything the detail band had open. Three fields: every path that changes which panel is
	//! showing has to put all three back, or a fold stays marked open on a panel that is gone.
	void ClearFold()
	{
		m_sOpenGroup = "";
		ClearInnerFold();
	}

	//------------------------------------------------------------------------------------------------
	//! Which section of the open panel is unfolded, set from outside for one case only: the tile
	//! column's garment link, which opens a garment panel with the section it stands for already
	//! unfolded. Landing folded would leave the player on a garment list with nothing saying why they
	//! were sent - see RK29_MenuTileColumn.OnGarmentLinkClicked. Every other unfold is this panel's
	//! own, through OnAttachmentGroupClicked.
	void SetOpenAttachmentGroup(string groupId)
	{
		m_sOpenAttachmentGroup = groupId;
	}

	//------------------------------------------------------------------------------------------------
	//! The two inner folds only, for a path changing what the open panel shows rather than closing
	//! it.
	void ClearInnerFold()
	{
		m_bHostListOpen = false;
		m_sOpenAttachmentGroup = "";
	}

	//------------------------------------------------------------------------------------------------
	void BuildDetail()
	{
		if (!m_wColDetail)
			return;

		string panel = string.Format("%1|%2", m_sOpenGroup, m_bHostListOpen);
		if (panel != m_sShownPanel)
		{
			m_sShownPanel = panel;
			m_bScrollTopPending = true;
			if (m_wDetailScroll)
				m_wDetailScroll.SetSliderPos(0, 0);
		}

		GetGame().GetCallqueue().Remove(SettleDetailScroll);
		GetGame().GetCallqueue().CallLater(SettleDetailScroll, 0, false);

		m_Menu.HoverTip().HideHoverTip();
		RK29_WidgetUtil.ClearChildren(m_wColDetail);
		m_aDetailRows.Clear();
		m_aDetailHandlers.Clear();
		m_aDetailTipHandlers.Clear();

		// nothing open: the band shows the soldier instead of 410 pixels of nothing. He is already
		// dressed - DressMannequin runs on every offer change - so all that happens here is the reveal.
		if (m_sOpenGroup == "")
		{
			SetDetailTitle("");
			m_Menu.Mannequin().RevealMannequin();
			return;
		}

		m_Menu.Mannequin().ShowMannequin(false);

		RK29_ResolvedGroup g = RK29_KitResolve.FindGroup(m_Menu.Offer(), m_sOpenGroup);
		if (!g)
		{
			SetDetailTitle("");
			return;
		}

		// a kit-level weapon group opens the weapon panel instead. The panel names itself, so no title.
		if (g.m_sOwnerWeapon == "" && g.IsWeaponGroup())
		{
			SetDetailTitle("");
			BuildWeaponPanel(g);
			return;
		}

		// a garment something seats on, or one with versions, opens as a panel rather than a list, for
		// the same reason a gun does: what rides on it, and its version pick, are edited under it - a
		// bare list folds the versions into one row and has nowhere to pick them. The panel names
		// itself, so no title - unless all it holds is one garment's version pick, which carries no
		// caption of its own.
		if (OpensAsGarmentPanel(g))
		{
			string title;
			if (RK29_MenuRowKit.SelectableRowCount(g) < 2
				&& !RK29_MenuRowKit.SlotHostsAttachment(m_Menu.Offer(), g.m_sWornSlot))
				title = g.m_sDisplayName;

			SetDetailTitle(title);
			BuildGarmentPanel(g);
			return;
		}

		// a gear set opens as a panel for the same reason a gun does: its variant and its own groups
		// are edited under it. The panel names itself, so no title.
		if (g.IsGearSetPick())
		{
			SetDetailTitle("");
			BuildGearSetPanel(g);
			return;
		}

		// a kit-level EXCLUSIVE group has nothing else naming it - its rows are bare answers under no
		// caption of their own, so the band's title is what says which question they answer
		if (g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
		{
			SetDetailTitle(g.m_sDisplayName);
			BuildExclusiveDetail(g);
			return;
		}

		// No title over a COUNTED group: the header stamped right under it opens with the same display
		// name, so a title band read "Medical" over "Medical".
		SetDetailTitle("");
		StampCountedHeader(g);
		BuildCountedDetail(g);
	}

	//------------------------------------------------------------------------------------------------
	protected void SettleDetailScroll()
	{
		if (!m_wDetailScroll || m_Menu.IsTornDown())
			return;

		if (m_bScrollTopPending)
		{
			m_bScrollTopPending = false;
			m_wDetailScroll.SetSliderPos(0, 0);
			return;
		}

		float x, y;
		m_wDetailScroll.GetSliderPos(x, y);
		m_wDetailScroll.SetSliderPos(0, 0);
		m_wDetailScroll.SetSliderPos(x, y);
	}

	//------------------------------------------------------------------------------------------------
	//! The header over a counted group's rows: its name on the left, and - when it spends a budget -
	//! that spend on the right beside the glyph naming the unit. One call, so the two sides cannot be
	//! asked for separately and disagree.
	protected void StampCountedHeader(notnull RK29_ResolvedGroup g)
	{
		RK29_EHeaderFlags flags;
		RK29_HeaderSupply supply;
		string caption = CountedHeaderCaption(g, flags, supply);
		RK29_MenuRowKit.StampHeader(m_wColDetail, caption, flags, supply);
	}

	//------------------------------------------------------------------------------------------------
	//! An empty title takes the band away rather than leaving its 32 pixels standing empty - the
	//! weapon panel names itself, so a blank title is the common case and not an accident.
	protected void SetDetailTitle(string title)
	{
		if (m_wDetailTitle)
			m_wDetailTitle.SetText(title);

		if (m_wDetailTitleBand)
			m_wDetailTitleBand.SetVisible(title != "");
	}

	//------------------------------------------------------------------------------------------------
	//! One weapon, whole: the gun as a tile that opens the weapon group's own entries and - while
	//! that list is closed - every group this gun owns. The open list replaces the tile, and picking
	//! any row folds it away again (OnDetailClicked). The owned groups fold the same way in
	//! StampOwnedChoice and share the one-open rule: unfolding either folds the other.
	protected void BuildWeaponPanel(notnull RK29_ResolvedGroup g)
	{
		if (m_bHostListOpen && RK29_MenuRowKit.SelectableRowCount(g) > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, WEAPON_HEADER);
			BuildExclusiveDetail(g);
			return;
		}

		// the same caption folded: the tile under it is the button that opens the list. A single-option
		// group gets neither - the header would promise a choice that does not exist, and the tile was a
		// button that did nothing. The panel then opens straight onto what the gun owns.
		if (RK29_MenuRowKit.SelectableRowCount(g) > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, WEAPON_HEADER);
			StampFoldTile(g, m_Menu.WeaponLabelOf(g), m_Menu.ResolvedWeaponPrefabOf(g),
				RK29_EMenuRowKind.HOST_FOLD, false, false);
		}

		StampVersionChoice(g);

		// keyed by the weapon ID this group currently resolves to, so a pick swap re-parents the panel
		// without touching the selection
		string weaponId = m_Menu.ResolvedWeaponIdOf(g);
		if (weaponId == "")
			return;

		StampOwnedGroups(weaponId);
	}

	//------------------------------------------------------------------------------------------------
	protected bool OpensAsGarmentPanel(notnull RK29_ResolvedGroup g)
	{
		if (!g.IsClothingGroup())
			return false;

		return RK29_MenuRowKit.SlotHostsAttachment(m_Menu.Offer(), g.m_sWornSlot)
			|| RK29_MenuRowKit.FoldsVersions(g);
	}

	//------------------------------------------------------------------------------------------------
	//! One garment, whole - BuildWeaponPanel's mirror, and deliberately the same three moves: the
	//! garment as a tile that opens its own list, then every group seating on it. A helmet with night
	//! vision under it is a gun with an optic under it; nothing about the fold differs, so the fold is
	//! the same one, and StampOwnedChoice stamps the sections unchanged.
	//!
	//! Keyed by the loadout slot rather than by the garment, unlike the weapon panel's weapon id: a
	//! group seats on whatever is worn in the slot, so swapping the helmet re-parents nothing.
	protected void BuildGarmentPanel(notnull RK29_ResolvedGroup g)
	{
		string caption = "CHANGE " + RK29_MenuRowKit.Upper(g.m_sDisplayName);

		if (m_bHostListOpen && RK29_MenuRowKit.SelectableRowCount(g) > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, caption);
			BuildExclusiveDetail(g);
			return;
		}

		// a slot offering one garment gets neither caption nor tile, exactly as a gun with one answer
		// does: the panel then opens straight onto what seats on it, which is the only question left
		if (RK29_MenuRowKit.SelectableRowCount(g) > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, caption);
			StampFoldTile(g, m_Menu.ExclusiveTileSummary(g), m_Menu.ExclusiveTilePreview(g),
				RK29_EMenuRowKind.HOST_FOLD, false, false);
		}

		StampVersionChoice(g);
		StampHostedGroups(g.m_sWornSlot);
	}

	//------------------------------------------------------------------------------------------------
	//! One gear set, whole - BuildGarmentPanel's three moves again: the set as a tile that opens its
	//! own list, then what the picked set brings: the variant choice, then each of its groups in the
	//! order the set lists them - by id off the definition, not by a walk of the offer, so the order
	//! is the author's. A fixed row (min = max) reads as a plain line in any of them.
	protected void BuildGearSetPanel(notnull RK29_ResolvedGroup g)
	{
		string caption = "CHANGE " + RK29_MenuRowKit.Upper(g.m_sDisplayName);

		if (m_bHostListOpen && RK29_MenuRowKit.SelectableCount(g) > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, caption);
			BuildExclusiveDetail(g);
			return;
		}

		RK29_ResolvedEntry chosen = RK29_GroupAnswer.PickedEntry(g, m_Menu.Picks());
		if (RK29_MenuRowKit.SelectableCount(g) > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, caption);
			StampFoldTile(g, m_Menu.EntryLabelIn(g, chosen), m_Menu.ExclusiveTilePreview(g),
				RK29_EMenuRowKind.HOST_FOLD, false, false);
		}

		if (!chosen)
			return;

		RK29_ResolvedGroup variants = m_Menu.VariantChoiceOf(chosen.m_sId);
		if (variants)
			StampOwnedChoice(variants);

		RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(chosen.m_Def);
		if (!gearSet)
			return;

		array<string> ids = {};
		RK29_KitResolve.GearSetGroupIdsOf(gearSet, ids, false);
		foreach (string id : ids)
		{
			// not offered - capped away by the variant or the kit, or nothing for this faction
			RK29_ResolvedGroup setGroup = RK29_KitResolve.FindGroup(m_Menu.Offer(), id);
			if (!setGroup || setGroup.m_sOwnerGearSet != chosen.m_sId)
				continue;

			if (setGroup.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
			{
				StampCountedHeader(setGroup);
				BuildCountedDetail(setGroup);
				continue;
			}

			// unlike a gun's single-answer seat, shown: here it is something the set issues, and
			// the panel is the one place that lists what that is
			if (RK29_MenuRowKit.SelectableCount(setGroup) > 0)
				StampOwnedChoice(setGroup);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Everything seating on the garment worn in this slot, in offer order. StampOwnedGroups' mirror,
	//! minus its three buckets: a garment slot holds seats and nothing else.
	//!
	//! The suppression differs by one term, and that term is the feature. A seat the worn garment
	//! cannot take has every row blocked, so SelectableCount reads 1 - under the usual two - and the
	//! plain test would drop the section from exactly the panel where the garment that would unblock
	//! it is being chosen. BlockedByHost is what keeps it on screen; see there for why a weapon seat
	//! never hits this.
	protected void StampHostedGroups(string garmentSlot)
	{
		foreach (RK29_ResolvedGroup g : m_Menu.Offer())
		{
			if (!g || !g.IsGarmentAttachmentGroup() || g.m_sGarmentSlot != garmentSlot)
				continue;

			if (RK29_MenuRowKit.SelectableCount(g) < 2 && !RK29_MenuRowKit.BlockedByHost(g))
				continue;

			StampOwnedChoice(g);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One folded tile, of two kinds: the weapon group's, which opens the list of guns, and an
	//! attachment group's, which unfolds that seat's answers in place. Both carry "+N more" - a tile
	//! picturing one answer says nothing about being a button. Only stamped while the fold is closed,
	//! so neither carries a highlight. A bare seat reads "None" with no picture, and the magnified
	//! badge and zoom text stand in for the list this tile replaces.
	protected void StampFoldTile(notnull RK29_ResolvedGroup g, string label, ResourceName prefab,
		RK29_EMenuRowKind kind, bool magnifiedBadge, bool showZoom)
	{
		Widget row = RK29_MenuRowKit.StampTile(m_wColDetail, label);
		if (!row)
			return;

		int index = PushDetailRow(g.m_sId, "");

		// the answer the label names, whichever caller wrote the label - except a seat the garment
		// refuses, whose label names no answer at all
		if (!RK29_MenuRowKit.BlockedByHost(g))
			RK29_MenuRowKit.ShowEntryMarks(row, RK29_GroupAnswer.PickedEntry(g, m_Menu.Picks()),
				m_Menu.HoverTip(), m_aDetailTipHandlers);

		RK29_MenuRowKit.FillPreview(row, prefab);
		RK29_MenuRowKit.FillGearSetIcon(row, RK29_GroupAnswer.PickedEntry(g, m_Menu.Picks()));
		RK29_MenuRowKit.ShowMoreHint(row, RK29_MenuRowKit.SelectableRowCount(g) - 1);

		if (magnifiedBadge)
			RK29_MenuRowKit.ShowMagnifiedBadge(row, "RowMagIcon");

		if (showZoom)
			RK29_MenuRowKit.ShowZoomText(row, prefab);

		m_Menu.AttachHandler(row, "RowButton", kind, index, m_aDetailHandlers);
	}

	//------------------------------------------------------------------------------------------------
	//! Everything one weapon owns, in panel order: its attachment-flavoured seats first, then any
	//! other single choice the gun makes - so no group in the offer is unreachable - then its counted
	//! groups. one walk, three buckets. An EXCLUSIVE group with one answer is not shown, and the
	//! synthesized loaded-magazine group is never a section: it is each count row's LOADED toggle.
	//! Sections come out in offer order, which RK29_KitSetup.m_aSectionOrder decides.
	protected void StampOwnedGroups(string weaponId)
	{
		array<RK29_ResolvedGroup> seats = {};
		array<RK29_ResolvedGroup> choices = {};
		array<RK29_ResolvedGroup> counted = {};

		foreach (RK29_ResolvedGroup g : m_Menu.Offer())
		{
			if (!g || g.m_sOwnerWeapon != weaponId)
				continue;

			if (g.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
			{
				counted.Insert(g);
				continue;
			}

			if (g.m_bLoaded)
				continue;

			// an attachment another pick rules out stays in sight, greyed with its reason
			bool ruledOut = g.IsAttachmentGroup() && RK29_MenuRowKit.HasBlockedEntry(g);
			if (RK29_MenuRowKit.SelectableCount(g) < 2 && !ruledOut)
				continue;

			if (g.IsAttachmentGroup())
				seats.Insert(g);
			else
				choices.Insert(g);
		}

		foreach (RK29_ResolvedGroup seat : seats)
			StampOwnedChoice(seat);

		foreach (RK29_ResolvedGroup choice : choices)
			StampOwnedChoice(choice);

		foreach (RK29_ResolvedGroup count : counted)
		{
			StampCountedHeader(count);
			BuildCountedDetail(count);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One EXCLUSIVE group a gun or a garment owns: its caption, then either the folded tile naming
	//! what that seat currently holds or - for the single group m_sOpenAttachmentGroup names - the
	//! flat list of its answers. The optic seat gets a caption like every other, rather than
	//! sectioning itself into 1X and magnified under a caption over a caption.
	protected void StampOwnedChoice(notnull RK29_ResolvedGroup g)
	{
		RK29_MenuRowKit.StampHeader(m_wColDetail, g.m_sDisplayName);

		if (m_sOpenAttachmentGroup == g.m_sId)
		{
			// the optic seat's list carries the magnified badge per row; every other seat is plain
			if (g.m_bIsOpticsPoint)
				BuildOpticDetail(g);
			else
				BuildExclusiveDetail(g);

			return;
		}

		RK29_KitSetup setup = RK29_MenuRowKit.Setup();
		RK29_ResolvedEntry chosen = RK29_GroupAnswer.PickedEntry(g, m_Menu.Picks());

		// A seat the worn garment cannot take stays folded and says so on the tile. "None" would be a
		// lie of the ordinary kind - it reports a choice the player declined, where what happened is
		// that the helmet cannot carry one - and unfolding four greyed rows to explain it spends the
		// panel's height on an answer the tile above already contains. The list is still one click
		// away for anyone who wants to see what the other helmet buys.
		string label = m_Menu.ExclusiveTileSummary(g);
		if (RK29_MenuRowKit.BlockedByHost(g))
			label = RK29_MenuRowKit.HostIncompatibleOf(m_Menu.Offer(), g);

		StampFoldTile(g, label, m_Menu.EntryPreviewPrefab(chosen, g),
			RK29_EMenuRowKind.ATTACHMENT_FOLD,
			setup && chosen && RK29_KitResolve.IsMagnifiedEntry(setup, g, chosen),
			chosen != null && g.m_bIsOpticsPoint);

		StampVersionChoice(g);
	}

	//------------------------------------------------------------------------------------------------
	protected void StampVersionChoice(notnull RK29_ResolvedGroup g)
	{
		RK29_ResolvedEntry chosen = RK29_GroupAnswer.PickedEntry(g, m_Menu.Picks());
		if (!chosen)
			return;

		array<RK29_ResolvedEntry> versions = {};
		RK29_MenuRowKit.VersionsOf(g, chosen, versions);
		if (versions.Count() < 2)
			return;

		RK29_MenuRowKit.StampHeader(m_wColDetail,
			RK29_Versions.HeadingOf(RK29_MenuRowKit.Setup(), chosen));

		if (m_sOpenAttachmentGroup == RK29_MenuRowKit.VersionFoldId(g.m_sId))
		{
			foreach (RK29_ResolvedEntry e : versions)
				StampEntryRow(g, e, chosen, VersionLabelIn(g, e));

			return;
		}

		Widget row = RK29_MenuRowKit.StampTile(m_wColDetail, VersionLabelIn(g, chosen));
		if (!row)
			return;

		int index = PushDetailRow(g.m_sId, "");
		m_aDetailRows[index].m_bVersions = true;

		RK29_MenuRowKit.FillPreview(row, m_Menu.EntryPreviewPrefab(chosen, g));
		RK29_MenuRowKit.ShowMoreHint(row, versions.Count() - 1);
		m_Menu.AttachHandler(row, "RowButton", RK29_EMenuRowKind.ATTACHMENT_FOLD, index,
			m_aDetailHandlers);
	}

	//------------------------------------------------------------------------------------------------
	protected string VersionLabelIn(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e)
	{
		string name = RK29_Versions.NameOf(RK29_MenuRowKit.Setup(), e);
		if (name != "")
			return name;

		return m_Menu.EntryLabelIn(g, e);
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildExclusiveDetail(notnull RK29_ResolvedGroup g)
	{
		RK29_ResolvedEntry current = RK29_GroupAnswer.PickedEntry(g, m_Menu.Picks());

		StampNoneRow(g, current);

		array<RK29_ResolvedEntry> rows = {};
		CollectRows(g, rows);
		RK29_MenuRowKit.CollapseVersions(rows, current);
		foreach (RK29_ResolvedEntry e : rows)
			StampEntryRow(g, e, current);
	}

	//------------------------------------------------------------------------------------------------
	//! The rows as RK29_ResolvedGroup.m_eSort wants them, donors still last. Drawing only: see
	//! RK29_KitResolve.PutDonorsLast. Insertion, so rows that tie keep the order of m_aEntries.
	protected void CollectRows(notnull RK29_ResolvedGroup g, notnull array<RK29_ResolvedEntry> outRows)
	{
		bool byName = g.m_eSort == RK29_ESort.NAME || g.m_eSort == RK29_ESort.GUN_TYPE;
		array<float> ranks = {};
		array<string> names = {};
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e)
				continue;

			bool donorOnly = RK29_MenuRowKit.IsDonorOnly(e);
			float rank = SortRankOf(g, e);
			string name;
			if (byName)
				name = m_Menu.EntryLabelIn(g, e);

			int at = outRows.Count();
			while (at > 0 && RK29_MenuRowKit.IsDonorOnly(outRows[at - 1]) == donorOnly
				&& (rank < ranks[at - 1] || (byName && rank == ranks[at - 1]
				&& name.Compare(names[at - 1], false) < 0)))
				at--;

			outRows.InsertAt(e, at);
			ranks.InsertAt(rank, at);
			names.InsertAt(name, at);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected float SortRankOf(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e)
	{
		if (g.m_eSort == RK29_ESort.STORAGE)
			return RK29_GarmentFacts.StorageSizeOf(m_Menu.EntryPreviewPrefab(e, g));

		if (g.m_eSort == RK29_ESort.ZOOM)
		{
			float minZoom;
			float maxZoom;
			RK29_ZoomRange.ReadZoomRange(m_Menu.EntryPreviewPrefab(e, g), minZoom, maxZoom);
			return maxZoom;
		}

		if (g.m_eSort != RK29_ESort.GUN_TYPE)
			return 0;

		RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e.m_Def);
		RK29_KitSetup setup = RK29_MenuRowKit.Setup();
		if (!gun || !setup)
			return 0;

		RK29_WeaponDef def = setup.FindWeaponDef(gun.m_sWeapon);
		if (!def)
			return 0;

		int rank = def.m_eType;
		if (gun.m_eBadge != RK29_EBadge.NONE)
			rank += BADGE_GUNS;
		return rank;
	}

	//------------------------------------------------------------------------------------------------
	//! The optic seat's answers as one flat list under StampOwnedChoice's caption, in the order the
	//! group sorts them (by zoom, so irons and collimators lead). The badge
	//! is asked per row through IsMagnifiedEntry, so order and badging are independent facts - the
	//! list is deliberately not split into 1x and magnified halves, which would order by inference.
	protected void BuildOpticDetail(notnull RK29_ResolvedGroup g)
	{
		RK29_KitSetup setup = RK29_MenuRowKit.Setup();
		RK29_ResolvedEntry current = RK29_GroupAnswer.PickedEntry(g, m_Menu.Picks());
		StampNoneRow(g, current);

		array<RK29_ResolvedEntry> rows = {};
		CollectRows(g, rows);
		RK29_MenuRowKit.CollapseVersions(rows, current);
		foreach (RK29_ResolvedEntry e : rows)
		{
			Widget row = StampEntryRow(g, e, current);
			if (row && setup && RK29_KitResolve.IsMagnifiedEntry(setup, g, e))
				RK29_MenuRowKit.ShowMagnifiedBadge(row, "RowMagIcon");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The bare answer, where the group allows one: the same tile as the answers, minus the picture.
	//! A shorter row here read as a heading rather than a choice.
	protected void StampNoneRow(notnull RK29_ResolvedGroup g, RK29_ResolvedEntry current)
	{
		// NoneAllowed, not the authored flag: a rule that withheld the bare answer takes the row
		// away rather than greying it. There is no entry behind it to carry a culprit, so a greyed
		// row could not say who blocked it - and a row that ignores a click has to say why
		if (!g.NoneAllowed())
			return;

		Widget noneRow = RK29_MenuRowKit.StampTile(m_wColDetail, "None");
		if (!noneRow)
			return;

		int noneIndex = PushDetailRow(g.m_sId, "");

		// an empty-slot glyph: a name over a blank picture box reads as a picture that failed to load
		Widget noneIcon = noneRow.FindAnyWidget("RowNoneIcon");
		if (noneIcon)
			noneIcon.SetVisible(true);

		m_Menu.SetPlateToggled(noneRow, "RowButton", "RowBg", current == null);
		ShowExclusionWarning(noneRow, g.m_aNoneExcludes);

		m_Menu.AttachHandler(noneRow, "RowButton", RK29_EMenuRowKind.DETAIL_ENTRY, noneIndex,
			m_aDetailHandlers);
	}

	//------------------------------------------------------------------------------------------------
	protected string GroupLabel(string groupId)
	{
		RK29_ResolvedGroup g = RK29_KitResolve.FindGroup(m_Menu.Offer(), groupId);
		if (!g)
			return "";
		return SectionLabel(g);
	}

	//------------------------------------------------------------------------------------------------
	protected string SectionLabel(notnull RK29_ResolvedGroup g)
	{
		if (g.m_sDisplayName != "")
			return g.m_sDisplayName;
		return g.m_sId;
	}

	//------------------------------------------------------------------------------------------------
	//! The white glyph on a choice that will take something away, and what it says on hover: the fact
	//! the greyed row states after the click, said before it on the row that causes it. Two hosts,
	//! one name: tile rows carry RowWarnIcon as a corner overlay, stepper rows carry it inside
	//! RowWarnCol so it takes a column rather than landing on a plus button.
	protected void ShowExclusionWarning(notnull Widget row, array<ref RK29_Exclusion> excludes)
	{
		if (!excludes)
			return;

		string note = ExclusionNoteOf(excludes);
		if (note == "")
			return;

		Widget host = row.FindAnyWidget("RowWarnCol");
		if (!host)
			host = row.FindAnyWidget("RowWarnIcon");
		if (!host)
			return;

		host.SetVisible(true);

		// Image and size-layout widgets ignore the cursor unless a layout says otherwise (vanilla authors
		// "Ignore Cursor" 0 onto every such widget it wants hovered), so the glyph never raised an enter
		// and the tip stayed shut. Every other tip owner here is a button or holds a text child.
		host.ClearFlags(WidgetFlags.IGNORE_CURSOR);
		m_Menu.HoverTip().AttachHoverTip(host, note, m_aDetailTipHandlers);
	}

	//------------------------------------------------------------------------------------------------
	protected string ExclusionNoteOf(notnull array<ref RK29_Exclusion> excludes)
	{
		array<string> notes = {};
		foreach (RK29_Exclusion exclusion : excludes)
		{
			array<RK29_ResolvedGroup> targets = {};
			RK29_ExclusionBlocks.CollectExclusionTargets(exclusion, m_Menu.Offer(), targets);
			array<string> effects = {};
			foreach (RK29_ResolvedGroup target : targets)
			{
				string effect = EffectOn(exclusion, target);
				if (effect != "")
					effects.Insert(effect);
			}
			if (effects.IsEmpty())
				continue;

			string note = SCR_StringHelper.Join(" ", effects);
			if (exclusion.m_iMoreThan > 0)
			{
				string weaponId, groupId, entryId;
				RK29_OfferPath.SplitTarget(exclusion.m_sWhen, weaponId, groupId, entryId);
				string counted = exclusion.m_iMoreThan.ToString();
				RK29_ResolvedGroup source = RK29_OfferPath.FindGroupOwnedBy(m_Menu.Offer(), weaponId, groupId);
				if (source && entryId == "")
					counted += " from " + SectionLabel(source);
				note = "Taking more than " + counted + ": " + note;
			}
			notes.Insert(note);
		}
		return SCR_StringHelper.Join("\n", notes);
	}

	//------------------------------------------------------------------------------------------------
	//! What the exclusion does to one section, by what goes or by what stays, whichever is the
	//! shorter list. Empty where it changes nothing on this side.
	protected string EffectOn(notnull RK29_Exclusion exclusion, notnull RK29_ResolvedGroup target)
	{
		array<string> gone = {};
		array<string> left = {};
		foreach (RK29_ResolvedEntry e : target.m_aEntries)
		{
			if (!e)
				continue;
			array<string> list = left;
			if (RK29_ExclusionBlocks.IsRuledOut(exclusion, m_Menu.Offer(), target, e))
				list = gone;
			string label = m_Menu.EntryLabelIn(target, e);
			if (!list.Contains(label))
				list.Insert(label);
		}

		string section = SectionLabel(target);
		bool noneGoes = target.m_bAllowEmpty
			&& RK29_ExclusionBlocks.IsRuledOut(exclusion, m_Menu.Offer(), target, null);
		if (gone.IsEmpty())
		{
			if (noneGoes)
				return section + " cannot be None.";
			return "";
		}
		if (left.IsEmpty())
			return "Blocks " + section + ".";

		if (gone.Count() <= NAMED_IN_NOTE && gone.Count() <= left.Count())
		{
			string blocks = "Blocks " + SCR_StringHelper.Join(", ", gone) + ".";
			if (noneGoes)
				blocks += " " + section + " cannot be None.";
			return blocks;
		}

		if (target.m_bAllowEmpty && !noneGoes)
			left.Insert("None");
		if (left.Count() <= NAMED_IN_NOTE)
			return "Limits " + section + " to " + SCR_StringHelper.Join(", ", left) + ".";
		return "Blocks some of " + section + ".";
	}

	//------------------------------------------------------------------------------------------------
	//! Why a greyed row is greyed, in terms of a row the player can go and change. The log's
	//! "AttachmentSuppressorMark3" names nothing they have seen or can click; what they need is the
	//! other pick and the section holding it, spelled the way the menu spells them.
	protected string BlockedTipOf(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e)
	{
		string what;
		if (e.m_sBlockedGroup != "")
		{
			RK29_ResolvedGroup src = RK29_KitResolve.FindGroup(m_Menu.Offer(), e.m_sBlockedGroup);
			if (src)
			{
				RK29_ResolvedEntry culprit = src.FindEntry(e.m_sBlockedEntry);
				if (culprit)
					what = m_Menu.EntryLabelIn(src, culprit) + " (" + src.m_sDisplayName + ")";
			}
		}

		// a garment attachment the picked garment cannot seat: what it needs is a host that can take it,
		// and the host's section is the row to change. Before the generic forms, whose "Needs
		// <culprit>" would name the very helmet that refuses it. The same sentence the tile column's
		// row carries, from RK29_MenuRowKit.HostNeedOf, so the two cannot drift.
		if (g.IsGarmentAttachmentGroup() && e.m_bBlockedMissing)
			return RK29_MenuRowKit.HostNeedOf(m_Menu.Offer(), g);

		if (g.IsClothingGroup() && !e.m_bByRule && e.m_sBlockedGroup != "")
		{
			if (e.m_sBlockedEntry == "")
				return "Leaves no room for " + GroupLabel(e.m_sBlockedGroup) + ", which this kit must wear.";
			if (what != "")
				return "Cannot be worn with " + what + ".";
		}

		if (e.m_bByRule)
		{
			string section = GroupLabel(e.m_sBlockedGroup);
			if (section == "")
				return "Ruled out by another choice.";
			if (e.m_sBlockedEntry == RK29_KitResolve.NONE_ENTRY)
				return "Cannot be taken while " + section + " is None.";
			if (e.m_iBlockedMoreThan > 0 && what == "")
				return string.Format("Cannot be taken with more than %1 from %2.", e.m_iBlockedMoreThan, section);
			if (e.m_iBlockedMoreThan > 0)
				return string.Format("Cannot be taken with more than %1x %2.", e.m_iBlockedMoreThan, what);
			if (what == "")
				what = section;
			return "Cannot be taken with " + what + ".";
		}

		if (e.m_bBlockedMissing)
		{
			if (what != "")
				return "Needs " + what + ".";
			return "Needs something this weapon is not carrying.";
		}

		if (what != "")
			return "Cannot be fitted alongside " + what + ".";
		return "The weapon itself leaves no room for this.";
	}

	//------------------------------------------------------------------------------------------------
	//! One answer of an EXCLUSIVE group, as the same compact tile the weapon column uses. Returns the
	//! stamped row for a caller with something to say on it - the optics sections' magnified badge.
	protected Widget StampEntryRow(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e,
		RK29_ResolvedEntry current, string label = "")
	{
		if (label == "")
			label = m_Menu.EntryLabelIn(g, e);

		Widget row = RK29_MenuRowKit.StampTile(m_wColDetail, label);
		if (!row)
			return null;

		int index = PushDetailRow(g.m_sId, e.m_sId);

		// a row of the optic seat says what its glass does in its bottom-left corner. The badge only said
		// which family a scope belongs to, and a 6x fixed and a 3-12x variable badge identically. Read
		// off the prefab, so it is right for glass nobody has written a line of config about.
		if (g.m_bIsOpticsPoint)
			RK29_MenuRowKit.ShowZoomText(row, m_Menu.EntryPreviewPrefab(e, g));

		m_Menu.SetPlateToggled(row, "RowButton", "RowBg", current && current.m_sId == e.m_sId);

		RK29_MenuRowKit.FillPreview(row, m_Menu.EntryPreviewPrefab(e, g));
		RK29_MenuRowKit.FillGearSetIcon(row, e);

		// before the blocked return: a greyed row still wears its marks
		RK29_MenuRowKit.ShowEntryMarks(row, e, m_Menu.HoverTip(), m_aDetailTipHandlers);

		// An attachment another of this kit's own picks rules out stays on screen - greyed, not
		// clickable, carrying the reason on hover. Taking it out of the list answered a question the
		// player never got to ask: the bayonet was simply gone, with nothing connecting that to the
		// suppressor just fitted.
		if (e.m_bBlocked)
		{
			row.SetOpacity(BLOCKED_DIM);
			RK29_MenuRowKit.MuteRowButtons(row);
			Widget blockedButton = row.FindAnyWidget("RowButton");
			if (blockedButton)
				m_Menu.HoverTip().AttachHoverTip(blockedButton, BlockedTipOf(g, e), m_aDetailTipHandlers);
			return row;
		}

		ShowExclusionWarning(row, e.m_aExcludes);

		m_Menu.AttachHandler(row, "RowButton", RK29_EMenuRowKind.DETAIL_ENTRY, index,
			m_aDetailHandlers);
		return row;
	}

	//------------------------------------------------------------------------------------------------
	//! One stepper row per item entry. Each stepper greys at the bound it stands on - the floor
	//! below, the entry's cap or the group's remaining budget above - and hovering it names that
	//! bound; the count is typed into as well as stepped, held to the same bounds. A row whose bounds
	//! have closed on one count loses its steppers to a padlock but keeps its LOADED toggle. The
	//! seated row is bound by its authored floor alone: stepping it to zero is legal, and the mark
	//! then moves to the best-stocked row on that chamber - unless it was put there empty on purpose.
	protected void BuildCountedDetail(notnull RK29_ResolvedGroup g)
	{
		// worked out once for the whole group rather than per row: the spend is the sum over every entry,
		// and the selector over these same entries is what the rows' LOADED toggles pick into
		int spend = GroupSpend(g);

		array<ref RK29_LoadRun> runs = {};
		int capacity = LoadOrderCapacityOf(g);
		bool custom = capacity > 0 && RK29_LoadOrder.ReadRuns(g, m_Menu.Picks(), runs);

		RK29_ResolvedGroup loadedGroup = null;
		if (!custom)
			loadedGroup = LoadedSiblingOf(g);
		string loadedId = SeatedEntryIdOf(loadedGroup);

		array<RK29_ResolvedEntry> rows = {};
		CollectRows(g, rows);
		foreach (RK29_ResolvedEntry e : rows)
		{
			if (!RK29_EntryItem.Cast(e.m_Def))
				continue;

			RK29_CountRowBounds bounds = new RK29_CountRowBounds();
			bounds.m_iCurrent = RK29_GroupAnswer.PickedCount(g, e, m_Menu.Picks());
			bounds.m_iSpend = spend;
			bounds.m_bPinned = RK29_MenuRowKit.IsPinnedEntry(e);
			bounds.m_bBlocked = e.m_bBlocked;
			bounds.m_bLoaded = loadedId != "" && e.m_sId == loadedId;
			bounds.m_LoadedGroup = loadedGroup;

			StampCountRow(g, e, bounds);
		}

		if (capacity > 0)
			StampLoadOrderHeader(g, custom);

		if (custom)
			BuildRunList(g, runs, capacity);
	}

	//------------------------------------------------------------------------------------------------
	protected int LoadOrderCapacityOf(notnull RK29_ResolvedGroup g)
	{
		if (!g.m_bOffersLoadOrder)
			return 0;

		RK29_KitSetup setup = RK29_MenuRowKit.Setup();
		if (!setup)
			return 0;

		RK29_WeaponDef def = setup.FindWeaponDef(g.m_sOwnerWeapon);
		if (!def)
			return 0;

		return RK29_LoadOrder.CapacityOf(def.m_sPrefab);
	}

	//------------------------------------------------------------------------------------------------
	protected void StampLoadOrderHeader(notnull RK29_ResolvedGroup g, bool custom)
	{
		string state = LOAD_ORDER_UNIFORM;
		if (custom)
			state = LOAD_ORDER_CUSTOM;

		Widget header = RK29_MenuRowKit.StampActionHeader(m_wColDetail, "",
			LOAD_ORDER_CAPTION + ": " + state);
		if (!header)
			return;

		int index = PushDetailRow(g.m_sId, "");
		m_Menu.AttachHandler(header, "HeaderAction", RK29_EMenuRowKind.LOAD_ORDER_SWITCH, index,
			m_aDetailHandlers);
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildRunList(notnull RK29_ResolvedGroup g, notnull array<ref RK29_LoadRun> runs,
		int capacity)
	{
		array<int> carried = {};
		CarriedOf(g, carried);

		foreach (int run, RK29_LoadRun each : runs)
		{
			StampRunRow(g, runs, run, carried, capacity);
			if (m_sOpenAttachmentGroup == RK29_LoadOrder.RunPickId(g.m_sId, run))
				StampRunShells(g, run, each.m_sEntry);
		}

		StampRunAdd(g, runs, capacity);
		StampRunShortfall(g, runs, carried, capacity);
	}

	//------------------------------------------------------------------------------------------------
	protected void StampRunRow(notnull RK29_ResolvedGroup g, notnull array<ref RK29_LoadRun> runs,
		int run, notnull array<int> carried, int capacity)
	{
		RK29_LoadRun each = runs[run];
		RK29_ResolvedEntry e = g.FindEntry(each.m_sEntry);
		if (!e)
			return;

		Widget row = GetGame().GetWorkspace().CreateWidgets(RUN_ROW_LAYOUT, m_wColDetail);
		if (!row)
			return;

		int index = PushDetailRow(g.m_sId, each.m_sEntry, run);

		RK29_WidgetUtil.SetText(row, "RunIndex", (run + 1).ToString());
		RK29_WidgetUtil.SetText(row, "RowName", m_Menu.EntryLabelIn(g, e));
		StampCountRowPicture(row, g, e);
		RK29_MenuRowKit.ShowMoreHint(row, RunShellChoices(g) - 1);
		m_Menu.AttachHandler(row, "RunShell", RK29_EMenuRowKind.ATTACHMENT_FOLD, index,
			m_aDetailHandlers);

		if (!RK29_LoadOrder.IsLeadRun(runs, run))
		{
			StampCountCell(row, RK29_LoadOrder.RestLength(runs, capacity), true, index);

			array<string> unused = {"BtnRemove", "BtnMinus", "BtnPlus"};
			foreach (string name : unused)
			{
				Widget button = row.FindAnyWidget(name);
				if (button)
					button.SetVisible(false);
			}
			return;
		}

		int max = RK29_LoadOrder.RunMax(g, runs, run, carried, capacity);
		StampCountCell(row, each.m_iLength, false, index);
		RK29_MenuRowKit.DimStepper(row, "BtnMinus", each.m_iLength > 1);
		RK29_MenuRowKit.DimStepper(row, "BtnPlus", each.m_iLength < max);

		m_Menu.AttachHandler(row, "BtnMinus", RK29_EMenuRowKind.COUNT_MINUS, index, m_aDetailHandlers);
		m_Menu.AttachHandler(row, "BtnPlus", RK29_EMenuRowKind.COUNT_PLUS, index, m_aDetailHandlers);
		m_Menu.AttachHandler(row, "BtnRemove", RK29_EMenuRowKind.RUN_REMOVE, index, m_aDetailHandlers);

		Widget minus = row.FindAnyWidget("BtnMinus");
		if (minus)
			m_Menu.HoverTip().AttachHoverTip(minus, "Min: 1", m_aDetailTipHandlers);

		Widget plus = row.FindAnyWidget("BtnPlus");
		if (plus)
			m_Menu.HoverTip().AttachHoverTip(plus, "Max: " + max.ToString(), m_aDetailTipHandlers);
	}

	//------------------------------------------------------------------------------------------------
	protected void StampRunShells(notnull RK29_ResolvedGroup g, int run, string current)
	{
		array<RK29_ResolvedEntry> rows = {};
		CollectRows(g, rows);
		foreach (RK29_ResolvedEntry e : rows)
		{
			if (!RK29_LoadOrder.IsRunShell(e))
				continue;

			Widget row = RK29_MenuRowKit.StampSlimRow(m_wColDetail, "");
			if (!row)
				continue;

			RK29_WidgetUtil.SetText(row, "RowName", m_Menu.EntryLabelIn(g, e));
			int index = PushDetailRow(g.m_sId, e.m_sId, run);
			m_Menu.SetPlateToggled(row, "RowButton", "RowBg", e.m_sId == current);
			m_Menu.AttachHandler(row, "RowButton", RK29_EMenuRowKind.DETAIL_ENTRY, index,
				m_aDetailHandlers);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StampRunAdd(notnull RK29_ResolvedGroup g, notnull array<ref RK29_LoadRun> runs,
		int capacity)
	{
		Widget row = GetGame().GetWorkspace().CreateWidgets(ADD_ROW_LAYOUT, m_wColDetail);
		if (!row)
			return;

		if (!RK29_LoadOrder.CanAddRun(runs, capacity))
		{
			Widget button = row.FindAnyWidget("BtnAdd");
			if (!button)
				return;

			button.SetOpacity(BLOCKED_DIM);
			SCR_ModularButtonComponent comp = SCR_ModularButtonComponent.FindComponent(button);
			if (comp)
				comp.IgnoreStandardInputs(true);
			return;
		}

		int index = PushDetailRow(g.m_sId, "");
		m_Menu.AttachHandler(row, "BtnAdd", RK29_EMenuRowKind.RUN_ADD, index, m_aDetailHandlers);
	}

	//------------------------------------------------------------------------------------------------
	protected void StampRunShortfall(notnull RK29_ResolvedGroup g, notnull array<ref RK29_LoadRun> runs,
		notnull array<int> carried, int capacity)
	{
		array<string> lines = {};
		ShortfallLines(g, runs, carried, capacity, lines);
		if (lines.IsEmpty())
			return;

		string text;
		foreach (int i, string line : lines)
		{
			if (i > 0)
				text += " | ";
			text += line;
		}

		Widget row = RK29_MenuRowKit.StampSlimRow(m_wColDetail, "");
		if (!row)
			return;

		RK29_WidgetUtil.SetText(row, "RowName", text);
		RK29_MenuRowKit.MuteRowButtons(row);

		ImageWidget icon = ImageWidget.Cast(row.FindAnyWidget("RowIcon"));
		if (!icon)
			return;

		icon.LoadImageFromSet(0, WARNING_IMAGESET, "warning");
		icon.SetSize(18, 18);
		icon.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	protected void ShortfallLines(notnull RK29_ResolvedGroup g, notnull array<ref RK29_LoadRun> runs,
		notnull array<int> carried, int capacity, notnull array<string> outLines)
	{
		array<int> shortBy = {};
		int seated = RK29_LoadOrder.EntryIndexOf(g, SeatedEntryIdOf(LoadedSiblingOf(g)));
		RK29_LoadOrder.Shortfalls(g, carried, seated, runs, capacity, shortBy);

		foreach (int i, int missing : shortBy)
		{
			if (missing <= 0 || !g.m_aEntries.IsIndexValid(i) || !g.m_aEntries[i])
				continue;

			outLines.Insert(RK29_LoadOrder.ShortfallLine(m_Menu.EntryLabelIn(g, g.m_aEntries[i]), missing));
		}
	}

	//------------------------------------------------------------------------------------------------
	void LoadOrderShortfallLines(notnull RK29_ResolvedGroup g, notnull array<string> outLines)
	{
		int capacity = LoadOrderCapacityOf(g);
		array<ref RK29_LoadRun> runs = {};
		if (capacity <= 0 || !RK29_LoadOrder.ReadRuns(g, m_Menu.Picks(), runs))
			return;

		array<int> carried = {};
		CarriedOf(g, carried);
		ShortfallLines(g, runs, carried, capacity, outLines);
	}

	//------------------------------------------------------------------------------------------------
	protected void CarriedOf(notnull RK29_ResolvedGroup g, notnull array<int> outCarried)
	{
		int overspend;
		RK29_GroupAnswer.ResolveCounts(g, m_Menu.Picks(), outCarried, overspend);
	}

	//------------------------------------------------------------------------------------------------
	protected int RunShellChoices(notnull RK29_ResolvedGroup g)
	{
		int choices = 0;
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (RK29_LoadOrder.IsRunShell(e))
				choices++;
		}
		return choices;
	}

	//------------------------------------------------------------------------------------------------
	//! One count row, against bounds the caller worked out once - see RK29_CountRowBounds.
	protected void StampCountRow(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e,
		notnull RK29_CountRowBounds bounds)
	{
		Widget row = GetGame().GetWorkspace().CreateWidgets(COUNT_ROW_LAYOUT, m_wColDetail);
		if (!row)
			return;

		int index = PushDetailRow(g.m_sId, e.m_sId);

		RK29_WidgetUtil.SetText(row, "RowName", m_Menu.EntryLabelIn(g, e));
		StampCountRowPicture(row, g, e);

		// before the blocked return: a greyed row still wears its marks
		RK29_MenuRowKit.ShowEntryMarks(row, e, m_Menu.HoverTip(), m_aDetailTipHandlers);

		// A COUNTED row can be ruled out too, and for a long time nothing said so: the flag was only ever
		// read on the exclusive rows, so a blocked magazine or grenade greyed nowhere and was issued
		// anyway. PickedCount already answers zero, so the row states zero and the steppers go.
		if (bounds.m_bBlocked)
		{
			row.SetOpacity(BLOCKED_DIM);
			StampCountCell(row, 0, true, index);
			RK29_MenuRowKit.StripStepperColumns(row);
			RK29_MenuRowKit.MuteRowButtons(row);
			m_Menu.HoverTip().AttachHoverTip(row, BlockedTipOf(g, e), m_aDetailTipHandlers);
			return;
		}

		ShowExclusionWarning(row, e.m_aExcludes);

		// a pinned row still has to say how many it issues; StampCountCell picks which widget states it
		StampCountCell(row, bounds.m_iCurrent, bounds.m_bPinned, index);

		// what one of this row costs the section budget rides the number it is spent on, pinned or not;
		// an unbudgeted group has no supplies to name and gets no tip at all
		if (g.m_eKind == RK29_EChoiceKind.BUDGETED && g.m_iBudget > 0)
		{
			Widget countBox = row.FindAnyWidget("RowCountSize");
			if (countBox)
				m_Menu.HoverTip().AttachHoverTip(countBox, RK29_MenuRowKit.CostTipOf(e),
					m_aDetailTipHandlers, true);
		}

		if (bounds.m_bPinned)
		{
			// no steppers, and so no stepper handlers and no stepper tips: the padlock is the whole answer.
			// The cost tip attached above is a different question and stays - see CostTipOf.
			RK29_MenuRowKit.StripStepperColumns(row);
			RK29_MenuRowKit.ShowPinnedLock(row);
		}
		else
		{
			StampCountSteppers(row, g, e, bounds, index);
		}

		// the chambering question survives the pin: which magazine the gun starts on is a separate choice
		StampLoadedToggle(row, bounds.m_LoadedGroup, bounds.m_bLoaded, bounds.m_iCurrent, index);
	}

	//------------------------------------------------------------------------------------------------
	//! One resolution, then one of two ways of picturing it: a magazine is marked with the ammo
	//! glyphs it carries, everything else gets the item's own render. Never both - the glyphs already
	//! say it.
	protected void StampCountRowPicture(notnull Widget row, notnull RK29_ResolvedGroup g,
		notnull RK29_ResolvedEntry e)
	{
		ResourceName itemPrefab = m_Menu.ItemEntryPrefab(e);
		int ammoFlags = RK29_MenuRowKit.AmmoTypeFlagsOf(itemPrefab);
		if (ammoFlags == 0)
		{
			RK29_MenuRowKit.StampItemPreview(row, itemPrefab);
			return;
		}

		// the empty prefab hides the render's column whole rather than leaving 40px open for nothing
		RK29_MenuRowKit.StampItemPreview(row, ResourceName.Empty);
		RK29_MenuRowKit.StampTraitIcons(row, ammoFlags);
	}

	//------------------------------------------------------------------------------------------------
	//! The two steppers of an adjustable count row: each greyed at the bound it is standing on, each
	//! naming that bound on hover. The greying and the sentence explaining it are read off the same
	//! bounds in the same method, so they cannot disagree about which limit is in the way.
	protected void StampCountSteppers(notnull Widget row, notnull RK29_ResolvedGroup g,
		notnull RK29_ResolvedEntry e, notnull RK29_CountRowBounds bounds, int index)
	{
		RK29_MenuRowKit.DimStepper(row, "BtnMinus", bounds.m_iCurrent > RK29_KitResolve.FloorOf(e));
		RK29_MenuRowKit.DimStepper(row, "BtnPlus",
			RK29_MenuRowKit.CanAddOne(g, e, bounds.m_iCurrent, bounds.m_iSpend));

		m_Menu.AttachHandler(row, "BtnMinus", RK29_EMenuRowKind.COUNT_MINUS, index, m_aDetailHandlers);
		m_Menu.AttachHandler(row, "BtnPlus", RK29_EMenuRowKind.COUNT_PLUS, index, m_aDetailHandlers);

		// the tips go into the same store as the handlers, so a detail rebuild frees both together
		Widget minus = row.FindAnyWidget("BtnMinus");
		if (minus)
			m_Menu.HoverTip().AttachHoverTip(minus, RK29_MenuRowKit.MinusTipOf(e), m_aDetailTipHandlers);

		Widget plus = row.FindAnyWidget("BtnPlus");
		if (!plus)
			return;

		// the row's own cap wins when both bind: raising the budget cannot help a row on its ceiling
		if (bounds.m_iCurrent < RK29_KitResolve.CeilingOf(e)
			&& RK29_MenuRowKit.BudgetBlocksAdd(g, e, bounds.m_iSpend))
			m_Menu.HoverTip().AttachHoverTip(plus, TIP_EXCEEDS_ALLOWED, m_aDetailTipHandlers, true);
		else
			m_Menu.HoverTip().AttachHoverTip(plus, RK29_MenuRowKit.PlusTipOf(e), m_aDetailTipHandlers);
	}

	//------------------------------------------------------------------------------------------------
	//! The number column of one count row, in whichever of its two forms this row can use: a plain
	//! RichText, all a pinned row can be given, or the edit box, which is the count display on a
	//! changeable row. Exactly one is ever visible. What the number means in either form is the
	//! stored total, the seated magazine included - moving the LOADED mark changes nothing the kit
	//! carries, and a LOADED row reading 0 means the gun starts empty.
	protected void StampCountCell(notnull Widget row, int current, bool pinned, int index)
	{
		TextWidget count = TextWidget.Cast(row.FindAnyWidget("RowCount"));
		EditBoxWidget edit = EditBoxWidget.Cast(row.FindAnyWidget("RowCountEdit"));

		if (pinned)
		{
			if (count)
			{
				count.SetVisible(true);
				count.SetText(current.ToString());
			}

			if (edit)
				edit.SetVisible(false);

			return;
		}

		if (count)
			count.SetVisible(false);

		if (!edit)
			return;

		edit.SetVisible(true);

		// Seeded before the handler is attached: the SetText inside EchoCount raises an OnChange, but
		// nothing is listening to this box yet. It still goes through EchoCount, so "every programmatic
		// SetText on a count box is guarded" holds for the file, and swapping the two calls cannot arm
		// it.
		EchoCount(edit, current);

		// COUNT_EDIT is routed on commit only, in the handler's own OnChange - see OnCountEdited
		m_Menu.AttachHandler(row, "RowCountEdit", RK29_EMenuRowKind.COUNT_EDIT, index,
			m_aDetailHandlers);
	}

	//------------------------------------------------------------------------------------------------
	//! The one way this menu writes into an edit box. EditBoxWidget.SetText fires OnChange in this
	//! engine, with finished true - the one state RK29_LoadoutRowHandler.OnChange routes onward - so
	//! the echo at the end of OnCountEdited arrived straight back in it, forever; the crash reported
	//! from the field is that stack overflow. The flag is raised around the write and read back
	//! through IsEditEcho. On the name box, an unguarded truncate would save a preset mid-typing.
	void GuardedSetText(notnull EditBoxWidget edit, string text)
	{
		m_bCountEditEcho = true;
		edit.SetText(text);
		m_bCountEditEcho = false;
	}

	//------------------------------------------------------------------------------------------------
	//! Writes the normalised number into a count row's edit box, unless the box already reads exactly
	//! that. The skip is not only an optimisation: no SetText means no OnChange, so it is the guard
	//! that kills the first re-entry where GuardedSetText's flag kills the loop.
	protected void EchoCount(notnull EditBoxWidget edit, int value)
	{
		string normalised = value.ToString();
		if (edit.GetText() == normalised)
			return;

		GuardedSetText(edit, normalised);
	}

	//------------------------------------------------------------------------------------------------
	//! Read by RK29_LoadoutRowHandler.OnChange, which cannot see the protected flag itself, so a
	//! write of ours is never mistaken for the player typing.
	bool IsEditEcho()
	{
		return m_bCountEditEcho;
	}

	//------------------------------------------------------------------------------------------------
	//! Holds one edit box to a character limit, in script because neither authored route works:
	//! vanilla's EditBoxFilterComponent tests `if (!m_wEditBox || !m_wMultilineEditBox)` where it
	//! means &&, so it refuses every widget in the game, and "Max Length" is multiline-only - a GUI
	//! parse error on the single-line boxes both of ours are. The write back is guarded twice, and
	//! truncation is by bytes, matching RK29_KitPresetStorage.Save, which trims first and governs.
	void CapEditLength(Widget w, int limit)
	{
		if (limit <= 0)
			return;

		EditBoxWidget edit = EditBoxWidget.Cast(w);
		if (!edit)
			return;

		string text = edit.GetText();
		if (text.Length() <= limit)
			return;

		GuardedSetText(edit, text.Substring(0, limit));
	}

	//------------------------------------------------------------------------------------------------
	//! The LOADED toggle on one counted row: lit on the entry the gun is seated with, dim on the
	//! others, clickable while the loaded sibling has more than one answer. No sibling means no
	//! toggle (see RK29_LoadedChamber.LoadedSiblingOf); a one-answer sibling lights but takes no handler. The count does not
	//! gate the mark - which row wears it is SeatedLoadedEntry's answer, not this stamp's - it only
	//! colors it, amber for a seated round the kit carries and red for a chamber with nothing left.
	protected void StampLoadedToggle(notnull Widget row, RK29_ResolvedGroup loadedGroup,
		bool isLoaded, int count, int index)
	{
		Widget box = row.FindAnyWidget("LoadedBox");

		if (!loadedGroup)
		{
			if (box)
				box.SetVisible(false);
			return;
		}

		if (box)
			box.SetVisible(true);

		m_Menu.SetPlateToggled(row, "BtnLoaded", "LoadedBg", isLoaded);

		// seated on a row held at zero means the whole chamber is dry - see LOADED_EMPTY. Only the
		// red case is painted: the row is built fresh every stamp, with the layout's amber
		if (isLoaded && count <= 0)
		{
			ImageWidget plate = ImageWidget.Cast(row.FindAnyWidget("LoadedBg"));
			if (plate)
				plate.SetColor(LOADED_EMPTY);
		}

		// the layout's light grey on the seated row's orange plate is barely a word; black is what reads
		TextWidget mark = TextWidget.Cast(row.FindAnyWidget("LoadedMark"));
		if (mark)
		{
			if (isLoaded)
			{
				mark.SetColor(Color.Black);
				mark.SetOpacity(RK29_MenuRowKit.STEP_LIT);
			}
			else
			{
				mark.SetColor(LOADED_IDLE);
				mark.SetOpacity(RK29_MenuRowKit.LOADED_DIM);
			}
		}

		if (RK29_MenuRowKit.SelectableCount(loadedGroup) > 1)
			m_Menu.AttachHandler(row, "BtnLoaded", RK29_EMenuRowKind.LOADED_TOGGLE, index,
				m_aDetailHandlers);
	}

	//------------------------------------------------------------------------------------------------
	//! Every entry's count against its own cost - what the resolver checks a BUDGETED group with.
	protected int GroupSpend(notnull RK29_ResolvedGroup g)
	{
		return RK29_MenuRowKit.GroupSpendOf(g, m_Menu.Picks());
	}

	//------------------------------------------------------------------------------------------------
	//! How far one stepper click travels: ten with Ctrl held, five with Shift, else one. Read off the
	//! two held-key actions the mod's input config puts in DialogContext - the context the dialog
	//! host re-activates every frame, so a plain key-state read is never needed. Ctrl wins when both
	//! are held.
	static int StepMultiplier()
	{
		InputManager im = GetGame().GetInputManager();
		if (!im)
			return 1;
		if (im.GetActionValue("RK29_StepTen") > 0)
			return 10;
		if (im.GetActionValue("RK29_StepFive") > 0)
			return 5;
		return 1;
	}

	//------------------------------------------------------------------------------------------------
	//! The highest count the group's budget leaves this entry; both the plus stepper and a typed
	//! number are bound by this one answer. Integer division on purpose. Negative headroom is floored
	//! at none rather than clamped through - a group already over budget is stepped down out of, and
	//! answering below what the row holds would drag the count with it on a press meant to raise it.
	protected int BudgetCeilingFor(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e,
		int current)
	{
		if (g.m_eKind != RK29_EChoiceKind.BUDGETED || g.m_iBudget <= 0 || e.m_iCost <= 0)
			return RK29_KitResolve.COUNT_HARD_CEILING;

		int headroom = (g.m_iBudget - GroupSpend(g)) / e.m_iCost;
		if (headroom < 0)
			headroom = 0;

		return current + headroom;
	}

	//------------------------------------------------------------------------------------------------
	//! The caption above a counted group - its name only. The three budget numbers come back in
	//! outSupply because they sit on the opposite side of the header line, inside the supply zone.
	//! Whether a row can be stepped is said on the row by its padlock - a group can hold a pinned
	//! entry and an adjustable one at once - so this answers the flags as well as the words.
	protected string CountedHeaderCaption(notnull RK29_ResolvedGroup g,
		out RK29_EHeaderFlags outFlags, out RK29_HeaderSupply outSupply)
	{
		outFlags = RK29_EHeaderFlags.NONE;
		outSupply = null;

		if (g.m_eKind != RK29_EChoiceKind.BUDGETED || g.m_iBudget <= 0)
			return g.m_sDisplayName;

		outFlags = RK29_EHeaderFlags.SUPPLY;
		outSupply = new RK29_HeaderSupply();
		outSupply.m_iSpend = GroupSpend(g);
		outSupply.m_iMin = g.m_iBudgetMin;
		outSupply.m_iMax = g.m_iBudget;
		return g.m_sDisplayName;
	}

	//------------------------------------------------------------------------------------------------
	//! The synthesized loaded-magazine selector standing over this counted group, or null when the
	//! offer carries none - then no row shows a LOADED toggle. The resolver owns the rule, what the
	//! counts then mean, and the suffix it is named off; all this adds is the offer to look in.
	protected RK29_ResolvedGroup LoadedSiblingOf(notnull RK29_ResolvedGroup g)
	{
		return RK29_LoadedChamber.LoadedSiblingOf(m_Menu.Offer(), g);
	}

	//------------------------------------------------------------------------------------------------
	//! Which row of the chamber wears the mark; "" for no selector at all. Through
	//! RK29_LoadedChamber.SeatedLoadedEntry and not the raw pick, so the row painted LOADED is the row
	//! the apply chambers - including when the mark has moved off a row the kit stopped carrying.
	protected string SeatedEntryIdOf(RK29_ResolvedGroup loaded)
	{
		if (!loaded)
			return "";

		RK29_ResolvedEntry seated = RK29_LoadedChamber.SeatedLoadedEntry(m_Menu.Offer(), loaded,
			m_Menu.Picks());
		if (!seated)
			return "";

		return seated.m_sId;
	}

	//------------------------------------------------------------------------------------------------
	//! Books one stamped detail row and answers the index its handler must carry. The invariant lives
	//! here: a row's handler index is its position in m_aDetailRows, so the ref is inserted and the
	//! index read off one call - spelled out per stamp site it is two arrays kept parallel by hand.
	protected int PushDetailRow(string groupId, string entryId, int run = -1)
	{
		RK29_MenuRowRef stamped = new RK29_MenuRowRef();
		stamped.m_sGroup = groupId;
		stamped.m_sEntry = entryId;
		stamped.m_iRun = run;
		m_aDetailRows.Insert(stamped);

		return m_aDetailRows.Count() - 1;
	}

	//------------------------------------------------------------------------------------------------
	//! Null for an index this column no longer has - a click routed from a handler the rebuild that
	//! freed its row has not yet taken away. Every consumer goes through this, so the test is once.
	protected RK29_MenuRowRef DetailRow(int index)
	{
		if (index < 0 || index >= m_aDetailRows.Count())
			return null;

		return m_aDetailRows[index];
	}

	//------------------------------------------------------------------------------------------------
	//! A folded group's tile: that group unfolds in place and everything else on the panel folds, the
	//! weapon list included. Nothing is picked, so only the detail column moves. Set rather than
	//! toggled - the tile exists only while the group is folded, and picking any row of the list it
	//! opened is what folds it again, in OnDetailClicked.
	void OnAttachmentGroupClicked(int index)
	{
		RK29_MenuRowRef stamped = DetailRow(index);
		if (!stamped)
			return;

		if (stamped.m_iRun >= 0)
		{
			string fold = RK29_LoadOrder.RunPickId(stamped.m_sGroup, stamped.m_iRun);
			if (m_sOpenAttachmentGroup == fold)
				fold = "";
			m_sOpenAttachmentGroup = fold;
			BuildDetail();
			return;
		}

		if (stamped.m_bVersions)
		{
			m_sOpenAttachmentGroup = RK29_MenuRowKit.VersionFoldId(stamped.m_sGroup);
			m_bHostListOpen = false;
			BuildDetail();
			return;
		}

		m_sOpenAttachmentGroup = stamped.m_sGroup;
		m_bHostListOpen = false;
		BuildDetail();
	}

	//------------------------------------------------------------------------------------------------
	void OnLoadOrderSwitch(int index)
	{
		RK29_MenuRowRef stamped = DetailRow(index);
		if (!stamped)
			return;

		RK29_ResolvedGroup g = RK29_KitResolve.FindGroup(m_Menu.Offer(), stamped.m_sGroup);
		if (!g)
			return;

		array<ref RK29_LoadRun> runs = {};
		bool custom = RK29_LoadOrder.ReadRuns(g, m_Menu.Picks(), runs);
		runs.Clear();
		if (!custom)
		{
			RK29_LoadRun seed = SeedRunOf(g);
			if (!seed)
				return;
			runs.Insert(seed);
		}

		m_sOpenAttachmentGroup = "";
		CommitRuns(g, runs);
	}

	//------------------------------------------------------------------------------------------------
	void OnRunAdd(int index)
	{
		array<ref RK29_LoadRun> runs = {};
		RK29_ResolvedGroup g = RunGroupOf(DetailRow(index), runs);
		if (!g || !RK29_LoadOrder.CanAddRun(runs, LoadOrderCapacityOf(g)))
			return;

		RK29_LoadOrder.AddRun(g, runs);
		m_sOpenAttachmentGroup = "";
		CommitRuns(g, runs);
	}

	//------------------------------------------------------------------------------------------------
	void OnRunRemove(int index)
	{
		RK29_MenuRowRef stamped = DetailRow(index);
		array<ref RK29_LoadRun> runs = {};
		RK29_ResolvedGroup g = RunGroupOf(stamped, runs);
		if (!g || !RK29_LoadOrder.IsLeadRun(runs, stamped.m_iRun))
			return;

		runs.RemoveOrdered(stamped.m_iRun);
		m_sOpenAttachmentGroup = "";
		CommitRuns(g, runs);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRunShellPicked(notnull RK29_MenuRowRef stamped)
	{
		array<ref RK29_LoadRun> runs = {};
		RK29_ResolvedGroup g = RunGroupOf(stamped, runs);
		if (!g || !runs.IsIndexValid(stamped.m_iRun)
			|| !RK29_LoadOrder.IsRunShell(g.FindEntry(stamped.m_sEntry)))
			return;

		RK29_LoadRun picked = runs[stamped.m_iRun];
		picked.m_sEntry = stamped.m_sEntry;
		if (RK29_LoadOrder.IsLeadRun(runs, stamped.m_iRun))
		{
			int max = RunMaxOf(g, runs, stamped.m_iRun);
			picked.m_iLength = Math.MinInt(picked.m_iLength, max);
		}

		m_sOpenAttachmentGroup = "";
		CommitRuns(g, runs);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRunStep(notnull RK29_MenuRowRef stamped, int step)
	{
		array<ref RK29_LoadRun> runs = {};
		RK29_ResolvedGroup g = RunGroupOf(stamped, runs);
		if (!g || !RK29_LoadOrder.IsLeadRun(runs, stamped.m_iRun))
			return;

		int current = runs[stamped.m_iRun].m_iLength;
		int max = RunMaxOf(g, runs, stamped.m_iRun);
		if (step > 0 && current >= max)
			return;

		int next = current + step * StepMultiplier();
		if (next < 1)
			next = 1;
		if (step > 0 && next > max)
			next = max;
		if (next == current)
			return;

		runs[stamped.m_iRun].m_iLength = next;
		CommitRuns(g, runs);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRunEdited(notnull RK29_MenuRowRef stamped, notnull EditBoxWidget edit)
	{
		array<ref RK29_LoadRun> runs = {};
		RK29_ResolvedGroup g = RunGroupOf(stamped, runs);
		if (!g || !RK29_LoadOrder.IsLeadRun(runs, stamped.m_iRun))
			return;

		int current = runs[stamped.m_iRun].m_iLength;
		string typed = edit.GetText();
		typed = typed.Trim();
		if (!RK29_MenuRowKit.IsWholeNumber(typed))
		{
			EchoCount(edit, current);
			return;
		}

		int max = RunMaxOf(g, runs, stamped.m_iRun);
		int next = Math.ClampInt(typed.ToInt(), 1, max);
		if (next == current)
		{
			EchoCount(edit, current);
			return;
		}

		runs[stamped.m_iRun].m_iLength = next;
		RK29_LoadOrder.WriteRuns(m_Menu.Picks(), g.m_sId, runs);
		GetGame().GetCallqueue().CallLater(m_Menu.AfterPickChangedDeferred, 0, false);
	}

	//------------------------------------------------------------------------------------------------
	protected RK29_ResolvedGroup RunGroupOf(RK29_MenuRowRef stamped, notnull array<ref RK29_LoadRun> outRuns)
	{
		if (!stamped)
			return null;

		RK29_ResolvedGroup g = RK29_KitResolve.FindGroup(m_Menu.Offer(), stamped.m_sGroup);
		if (!g || !RK29_LoadOrder.ReadRuns(g, m_Menu.Picks(), outRuns))
			return null;

		return g;
	}

	//------------------------------------------------------------------------------------------------
	protected int RunMaxOf(notnull RK29_ResolvedGroup g, notnull array<ref RK29_LoadRun> runs, int run)
	{
		array<int> carried = {};
		CarriedOf(g, carried);
		return RK29_LoadOrder.RunMax(g, runs, run, carried, LoadOrderCapacityOf(g));
	}

	//------------------------------------------------------------------------------------------------
	protected RK29_LoadRun SeedRunOf(notnull RK29_ResolvedGroup g)
	{
		RK29_ResolvedEntry seed = g.FindEntry(SeatedEntryIdOf(LoadedSiblingOf(g)));
		if (!RK29_LoadOrder.IsRunShell(seed))
		{
			seed = null;
			foreach (RK29_ResolvedEntry e : g.m_aEntries)
			{
				if (RK29_LoadOrder.IsRunShell(e))
				{
					seed = e;
					break;
				}
			}
		}

		if (!seed)
			return null;

		RK29_LoadRun run = new RK29_LoadRun();
		run.m_sEntry = seed.m_sId;
		return run;
	}

	//------------------------------------------------------------------------------------------------
	protected void CommitRuns(notnull RK29_ResolvedGroup g, notnull array<ref RK29_LoadRun> runs)
	{
		RK29_LoadOrder.WriteRuns(m_Menu.Picks(), g.m_sId, runs);
		m_Menu.AfterPickChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! The pick lands on the ammo group's loaded sibling, naming the entry this row is for; the
	//! ordinary pick path rebuilds from there, which moves the mark onto the row just clicked.
	void OnLoadedToggle(int index)
	{
		RK29_MenuRowRef stamped = DetailRow(index);
		if (!stamped)
			return;

		RK29_ResolvedGroup g = RK29_KitResolve.FindGroup(m_Menu.Offer(), stamped.m_sGroup);
		if (!g)
			return;

		RK29_ResolvedGroup loaded = LoadedSiblingOf(g);
		if (!loaded)
			return;

		string entryId = stamped.m_sEntry;
		if (entryId == "")
			return;

		RK29_ResolvedEntry clicked = loaded.FindEntry(entryId);
		if (!clicked)
			return;

		// Marking a row the kit carries none of while the chamber has stock elsewhere is the player
		// asking for an empty chamber - kit the magazines, then move the mark onto the row held at
		// zero. Said here because only the click knows it: a moment later the pick is
		// indistinguishable from a mark whose row was emptied under it, which asks for the opposite.
		// A chamber with nothing on it at all is not flagged - it is empty whatever it names, and
		// the first row to be stocked should take the mark.
		bool chamberHasStock = RK29_LoadedChamber.FullestLoadedEntry(m_Menu.Offer(), loaded,
			m_Menu.Picks()) != null;
		bool rowIsEmpty = RK29_LoadedChamber.CarriedCountOfLoaded(m_Menu.Offer(), loaded, clicked,
			m_Menu.Picks()) <= 0;

		int count = 1;
		if (rowIsEmpty && chamberHasStock)
			count = RK29_LoadedChamber.LOADED_PICK_EMPTY;

		m_Menu.SetPick(loaded.m_sId, entryId, count);
		m_Menu.AfterPickChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! Unfolds this weapon group's entries in place, and folds them away again; nothing is picked, so
	//! only the detail column moves. Whatever group of the gun was unfolded folds with it either way
	//! round: opening cannot leave a seat of the old gun standing open, and closing must not leave
	//! one seat marked open on a panel that is going back to showing every seat folded.
	void ToggleHostList()
	{
		m_bHostListOpen = !m_bHostListOpen;
		m_sOpenAttachmentGroup = "";
		BuildDetail();
	}

	//------------------------------------------------------------------------------------------------
	void OnDetailClicked(int index)
	{
		RK29_MenuRowRef stamped = DetailRow(index);
		if (!stamped)
			return;

		if (stamped.m_iRun >= 0)
		{
			OnRunShellPicked(stamped);
			return;
		}

		// a pick folds the panel back up whichever list it came out of: the panel then shows what the
		// newly chosen gun owns, and the answer just chosen is read on its own folded tile
		ClearInnerFold();

		string groupId = stamped.m_sGroup;
		string entryId = stamped.m_sEntry;

		m_Menu.SetPick(groupId, entryId);
		ClearSiblingSlotPicks(groupId, entryId);

		// A garment pick is its own confirmation: one answer, and the thing worth looking at next is
		// the soldier wearing it - so the group closes and BuildDetail brings the mannequin back. A
		// seat on a gun does not close: the panel it would close is the weapon's own. Counted groups
		// stay open: a number is edited.
		//
		// A garment something seats on, or one with versions, is a panel and not a bare list, so it
		// follows the gun instead:
		// closing it would take away the section the pick just changed. Swapping to the helmet that
		// takes night vision has to leave that section standing - it is the whole point of the swap -
		// and a pick inside the section is read on its own folded tile, the way a gun's is.
		//
		// Face paint closes like a bare garment, and needs it more: its rows carry no picture, so the
		// soldier is the only place the answer can be seen.
		RK29_ResolvedGroup picked = RK29_KitResolve.FindGroup(m_Menu.Offer(), groupId);
		if (picked && (picked.IsClothingGroup() || picked.IsGarmentAttachmentGroup())
			&& !RK29_MenuRowKit.SlotHostsAttachment(m_Menu.Offer(), GarmentSlotOf(picked))
			&& !OpensAsGarmentPanel(picked))
			SetOpenGroup("");
		else if (picked && picked.IsFacePaintGroup())
			SetOpenGroup("");

		m_Menu.AfterPickChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! The loadout slot a worn group answers for, from either side of it: the slot a clothing group
	//! dresses, or the slot of the garment an attachment seats on. Both name the same panel, which is
	//! what lets one test decide whether a pick closes it.
	protected string GarmentSlotOf(notnull RK29_ResolvedGroup g)
	{
		if (g.IsClothingGroup())
			return g.m_sWornSlot;

		return g.m_sGarmentSlot;
	}

	//------------------------------------------------------------------------------------------------
	//! One attachment point, one attachment. Several groups may ask about the same seat - the optic
	//! point is authored as a 1x tier and a magnified tier, so an override can take one away - so
	//! seating out of one tier states explicitly that every sibling tier is bare: the resolver reads
	//! a group with no pick as merely defaulting to bare, so only the pick written here empties it.
	//! Choosing None clears nothing, and a group with no seat of its own shares with nobody.
	protected void ClearSiblingSlotPicks(string groupId, string entryId)
	{
		if (entryId == "")
			return;

		RK29_ResolvedGroup picked = RK29_KitResolve.FindGroup(m_Menu.Offer(), groupId);
		if (!picked || !picked.IsAttachmentGroup())
			return;

		foreach (RK29_ResolvedGroup g : m_Menu.Offer())
		{
			if (!g || g.m_sId == groupId)
				continue;
			if (!picked.SharesSeatWith(g))
				continue;

			m_Menu.SetPick(g.m_sId, "");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Client-side clamp only: the resolver clamps again on every read, and the server re-clamps the
	//! parsed picks against its own offer. `step` is the button's direction, one either way; a held
	//! modifier scales it (Shift five, Ctrl ten) and the same bounds then clamp the whole stride, so
	//! a big step near a limit lands on the limit rather than being refused.
	void OnCountStep(int index, int step)
	{
		RK29_MenuRowRef stamped = DetailRow(index);
		if (!stamped)
			return;

		if (stamped.m_iRun >= 0)
		{
			OnRunStep(stamped, step);
			return;
		}

		RK29_ResolvedGroup g = RK29_KitResolve.FindGroup(m_Menu.Offer(), stamped.m_sGroup);
		if (!g)
			return;

		RK29_ResolvedEntry e = g.FindEntry(stamped.m_sEntry);
		if (!e)
			return;

		// the authored floor and nothing else: a row the gun is loaded from may be stepped all the way to
		// zero, and the mark leaves it for whatever is still stocked - or the apply pass clears the muzzle,
		// which is also what an empty chamber the player asked for rides out on
		int low = RK29_KitResolve.FloorOf(e);
		int high = RK29_KitResolve.CeilingOf(e);

		int current = RK29_GroupAnswer.PickedCount(g, e, m_Menu.Picks());

		// the budget was the one bound this path never checked: DimStepper greys the plus but the button
		// stays clickable, so a budgeted group could be stepped to 6/5 - and the server, finding an
		// over-budget pick set, silently reset the whole kit to defaults. Checked only upwards, so a
		// group already over its budget can still be stepped back down - and a stride that would
		// overrun the budget stops at it
		int budgetHigh = BudgetCeilingFor(g, e, current);
		if (step > 0 && current >= budgetHigh)
			return;
		if (step > 0 && budgetHigh < high)
			high = budgetHigh;

		int next = current + step * StepMultiplier();
		if (next < low)
			next = low;
		if (next > high)
			next = high;
		if (next == current)
			return;

		m_Menu.SetCount(g.m_sId, e.m_sId, next);
		m_Menu.AfterPickChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! A count typed into a row's edit box and committed - enter, or the box losing focus - held to
	//! the same three bounds OnCountStep uses. Anything that is not a plain run of digits is not
	//! guessed at: the box is put back and no pick moves, an empty box included. A value that clamps
	//! onto the count already held triggers no rebuild and is normalised in place.
	//! Normalising is what used to crash the game: every write goes through EchoCount, and the first
	//! thing here is a refusal to answer a change EchoCount is itself making - SetText raises
	//! OnChange, so an unguarded echo re-enters until the VM runs out of stack.
	void OnCountEdited(int index, Widget w)
	{
		if (m_bCountEditEcho)
			return;

		EditBoxWidget edit = EditBoxWidget.Cast(w);
		RK29_MenuRowRef stamped = DetailRow(index);
		if (!edit || !stamped)
			return;

		if (stamped.m_iRun >= 0)
		{
			OnRunEdited(stamped, edit);
			return;
		}

		RK29_ResolvedGroup g = RK29_KitResolve.FindGroup(m_Menu.Offer(), stamped.m_sGroup);
		if (!g)
			return;

		RK29_ResolvedEntry e = g.FindEntry(stamped.m_sEntry);
		if (!e)
			return;

		int current = RK29_GroupAnswer.PickedCount(g, e, m_Menu.Picks());

		string typed = edit.GetText();
		typed = typed.Trim();
		if (!RK29_MenuRowKit.IsWholeNumber(typed))
		{
			EchoCount(edit, current);
			return;
		}

		int low = RK29_KitResolve.FloorOf(e);
		int high = RK29_KitResolve.CeilingOf(e);

		int budgetHigh = BudgetCeilingFor(g, e, current);
		if (budgetHigh < high)
			high = budgetHigh;

		// an exhausted budget can bind below the floor the config authored for the row, and a kit is not
		// allowed to issue fewer than that floor whatever the supplies say - so the floor wins the tie
		if (high < low)
			high = low;

		int next = typed.ToInt();
		if (next < low)
			next = low;
		if (next > high)
			next = high;

		if (next == current)
		{
			EchoCount(edit, current);
			return;
		}

		m_Menu.SetCount(g.m_sId, e.m_sId, next);
		// Next frame, not now: this runs inside the edit box's own change event, and the rebuild
		// destroys that box and frees the handler still on the stack. The Remove pairing with this
		// arm is RK29_LoadoutMenu.ReleaseBookkeeping's, not this class's.
		GetGame().GetCallqueue().CallLater(m_Menu.AfterPickChangedDeferred, 0, false);
	}
}
