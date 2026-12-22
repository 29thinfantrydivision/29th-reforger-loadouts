//------------------------------------------------------------------------------------------------
//! The detail band: the open tile's entries, as a weapon panel, an exclusive list or counted rows.
//! Holds three fold fields and the book indexing its stamped rows. The two writers are split by
//! question: the tile column decides which group is open, through SetOpenGroup,
//! SetSelectedWeaponGroup, ClearFold and ClearInnerFold; this panel decides how far it unfolds.
//------------------------------------------------------------------------------------------------
class RK29_MenuDetailPanel : RK29_MenuPanel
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

	//------------------------------------------------------------------------------------------------
	void Init(notnull RK29_LoadoutMenu menu, Widget colDetail, ScrollLayoutWidget detailScroll,
		TextWidget detailTitle, Widget titleBand)
	{
		Bind(menu);
		m_wColDetail = colDetail;
		m_wDetailScroll = detailScroll;
		m_wDetailTitle = detailTitle;
		m_wDetailTitleBand = titleBand;
	}

	//------------------------------------------------------------------------------------------------
	void Release()
	{
		GetGame().GetCallqueue().Remove(SettleDetailScroll);

		ForgetRows();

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
		ForgetRows();

		// nothing open: the band shows the soldier instead of 410 pixels of nothing. He is already
		// dressed - DressMannequin runs on every offer change - so all that happens here is the reveal.
		if (m_sOpenGroup == "")
		{
			SetDetailTitle("");
			m_Menu.Mannequin().RevealMannequin();
			return;
		}

		m_Menu.Mannequin().ShowMannequin(false);

		RK29_ResolvedGroup g = m_Edit.Group(m_sOpenGroup);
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
			if (g.RowCount() < 2
				&& !RK29_MenuRowKit.SlotHostsAttachment(m_Edit.Groups(), g.m_sWornSlot))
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
		if (m_bHostListOpen && g.RowCount() > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, WEAPON_HEADER);
			BuildExclusiveDetail(g);
			return;
		}

		// the same caption folded: the tile under it is the button that opens the list. A single-option
		// group gets neither - the header would promise a choice that does not exist, and the tile was a
		// button that did nothing. The panel then opens straight onto what the gun owns.
		if (g.RowCount() > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, WEAPON_HEADER);
			StampFoldTile(g, RK29_MenuWords.GunNameOf(m_Edit.Answer(g)), RK29_MenuWords.PictureOf(m_Edit.Answer(g)),
				RK29_EMenuRowKind.HOST_FOLD, false, false);
		}

		StampVersionChoice(g);

		// keyed by the weapon ID this group currently resolves to, so a pick swap re-parents the panel
		// without touching the selection
		string weaponId = m_Edit.GunOf(g);
		if (weaponId == "")
			return;

		StampOwnedGroups(weaponId);
	}

	//------------------------------------------------------------------------------------------------
	protected bool OpensAsGarmentPanel(notnull RK29_ResolvedGroup g)
	{
		if (!g.IsClothingGroup())
			return false;

		return RK29_MenuRowKit.SlotHostsAttachment(m_Edit.Groups(), g.m_sWornSlot)
			|| g.FoldsVersions();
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

		if (m_bHostListOpen && g.RowCount() > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, caption);
			BuildExclusiveDetail(g);
			return;
		}

		// a slot offering one garment gets neither caption nor tile, exactly as a gun with one answer
		// does: the panel then opens straight onto what seats on it, which is the only question left
		if (g.RowCount() > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, caption);
			StampFoldTile(g, m_Edit.AnswerText(g), RK29_MenuWords.PictureOf(m_Edit.Answer(g)),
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

		if (m_bHostListOpen && g.AnswerCount() > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, caption);
			BuildExclusiveDetail(g);
			return;
		}

		RK29_ResolvedEntry chosen = m_Edit.Answer(g);
		if (g.AnswerCount() > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, caption);
			StampFoldTile(g, RK29_MenuWords.NameOf(chosen), RK29_MenuWords.PictureOf(m_Edit.Answer(g)),
				RK29_EMenuRowKind.HOST_FOLD, false, false);
		}

		if (!chosen)
			return;

		RK29_ResolvedGroup variants = m_Edit.VariantChoiceOf(chosen.m_sId);
		if (variants)
			StampOwnedChoice(variants);

		RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(chosen.m_Def);
		if (!gearSet)
			return;

		array<string> ids = {};
		gearSet.CollectGroupIds(ids, false);
		foreach (string id : ids)
		{
			// not offered - capped away by the variant or the kit, or nothing for this faction
			RK29_ResolvedGroup setGroup = m_Edit.Group(id);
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
			if (setGroup.AnswerCount() > 0)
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
		foreach (RK29_ResolvedGroup g : m_Edit.Groups())
		{
			if (!g || !g.IsGarmentAttachmentGroup() || g.m_sGarmentSlot != garmentSlot)
				continue;

			if (g.AnswerCount() < 2 && !g.IsRefusedByHost())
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

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId);

		// the answer the label names, whichever caller wrote the label - except a seat the garment
		// refuses, whose label names no answer at all
		if (!g.IsRefusedByHost())
			RK29_MenuRowKit.ShowEntryMarks(row, m_Edit.Answer(g),
				m_Menu.HoverTip(), m_aTips);

		RK29_MenuRowKit.FillPreview(row, prefab);
		RK29_MenuRowKit.FillGearSetIcon(row, m_Edit.Answer(g));
		RK29_MenuRowKit.ShowMoreHint(row, g.RowCount() - 1);

		if (magnifiedBadge)
			RK29_MenuRowKit.ShowMagnifiedBadge(row, "RowMagIcon");

		if (showZoom)
			RK29_MenuRowKit.ShowZoomText(row, prefab);

		Attach(row, "RowButton", kind, stamped);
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

		foreach (RK29_ResolvedGroup g : m_Edit.Groups())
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
			bool ruledOut = g.IsAttachmentGroup() && g.HasBlockedEntry();
			if (g.AnswerCount() < 2 && !ruledOut)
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

		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		RK29_ResolvedEntry chosen = m_Edit.Answer(g);

		// A seat the worn garment cannot take stays folded and says so on the tile. "None" would be a
		// lie of the ordinary kind - it reports a choice the player declined, where what happened is
		// that the helmet cannot carry one - and unfolding four greyed rows to explain it spends the
		// panel's height on an answer the tile above already contains. The list is still one click
		// away for anyone who wants to see what the other helmet buys.
		string label = m_Edit.AnswerText(g);
		if (g.IsRefusedByHost())
			label = RK29_MenuWords.HostIncompatibleOf(m_Edit.Groups(), g);

		StampFoldTile(g, label, RK29_MenuWords.PictureOf(chosen),
			RK29_EMenuRowKind.ATTACHMENT_FOLD,
			setup && chosen && g.IsMagnified(chosen),
			chosen != null && g.m_bIsOpticsPoint);

		StampVersionChoice(g);
	}

	//------------------------------------------------------------------------------------------------
	protected void StampVersionChoice(notnull RK29_ResolvedGroup g)
	{
		RK29_ResolvedEntry chosen = m_Edit.Answer(g);
		if (!chosen)
			return;

		array<RK29_ResolvedEntry> versions = {};
		RK29_Versions.VersionsIn(g, chosen, versions);
		if (versions.Count() < 2)
			return;

		RK29_MenuRowKit.StampHeader(m_wColDetail,
			RK29_Versions.HeadingOf(chosen));

		if (m_sOpenAttachmentGroup == RK29_MenuRowKit.VersionFoldId(g.m_sId))
		{
			foreach (RK29_ResolvedEntry e : versions)
				StampEntryRow(g, e, chosen, VersionLabelIn(g, e));

			return;
		}

		Widget row = RK29_MenuRowKit.StampTile(m_wColDetail, VersionLabelIn(g, chosen));
		if (!row)
			return;

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId);
		stamped.m_bVersions = true;

		RK29_MenuRowKit.FillPreview(row, chosen.Picture());
		RK29_MenuRowKit.ShowMoreHint(row, versions.Count() - 1);
		Attach(row, "RowButton", RK29_EMenuRowKind.ATTACHMENT_FOLD, stamped);
	}

	//------------------------------------------------------------------------------------------------
	protected string VersionLabelIn(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e)
	{
		string name = RK29_Versions.NameOf(e);
		if (name != "")
			return name;

		return e.Label();
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildExclusiveDetail(notnull RK29_ResolvedGroup g)
	{
		RK29_ResolvedEntry current = m_Edit.Answer(g);

		StampNoneRow(g, current);

		array<RK29_ResolvedEntry> rows = {};
		CollectRows(g, rows);
		RK29_Versions.Collapse(rows, current);
		foreach (RK29_ResolvedEntry e : rows)
			StampEntryRow(g, e, current);
	}

	//------------------------------------------------------------------------------------------------
	//! The rows as RK29_ResolvedGroup.m_eSort wants them, donors still last. Drawing only: see
	//! RK29_ResolvedGroup.PutDonorsLast. Insertion, so rows that tie keep the order of m_aEntries.
	protected void CollectRows(notnull RK29_ResolvedGroup g, notnull array<RK29_ResolvedEntry> outRows)
	{
		bool byName = g.m_eSort == RK29_ESort.NAME || g.m_eSort == RK29_ESort.GUN_TYPE;
		array<float> ranks = {};
		array<string> names = {};
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e)
				continue;

			bool donorOnly = e.IsDonorOnly();
			float rank = SortRankOf(g, e);
			string name;
			if (byName)
				name = e.Label();

			int at = outRows.Count();
			while (at > 0 && outRows[at - 1].IsDonorOnly() == donorOnly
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
			return RK29_GarmentFacts.StorageSizeOf(e.Picture());

		if (g.m_eSort == RK29_ESort.ZOOM)
		{
			float minZoom;
			float maxZoom;
			RK29_ZoomRange.ReadZoomRange(e.Picture(), minZoom, maxZoom);
			return maxZoom;
		}

		if (g.m_eSort != RK29_ESort.GUN_TYPE)
			return 0;

		RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e.m_Def);
		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		if (!gun || !setup)
			return 0;

		RK29_WeaponDef def = setup.m_Weapons.Find(gun.m_sWeapon);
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
		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		RK29_ResolvedEntry current = m_Edit.Answer(g);
		StampNoneRow(g, current);

		array<RK29_ResolvedEntry> rows = {};
		CollectRows(g, rows);
		RK29_Versions.Collapse(rows, current);
		foreach (RK29_ResolvedEntry e : rows)
		{
			Widget row = StampEntryRow(g, e, current);
			if (row && setup && g.IsMagnified(e))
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

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId);

		// an empty-slot glyph: a name over a blank picture box reads as a picture that failed to load
		Widget noneIcon = noneRow.FindAnyWidget("RowNoneIcon");
		if (noneIcon)
			noneIcon.SetVisible(true);

		Light(noneRow, current == null);
		ShowExclusionWarning(noneRow, g.m_aNoneExcludes);

		Attach(noneRow, "RowButton", RK29_EMenuRowKind.DETAIL_ENTRY, stamped);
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

		string note = RK29_MenuWords.ExclusionNoteOf(m_Edit.Groups(), excludes);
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
		Tip(host, note);
	}

	//------------------------------------------------------------------------------------------------
	//! One answer of an EXCLUSIVE group, as the same compact tile the weapon column uses. Returns the
	//! stamped row for a caller with something to say on it - the optics sections' magnified badge.
	protected Widget StampEntryRow(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e,
		RK29_ResolvedEntry current, string label = "")
	{
		if (label == "")
			label = e.Label();

		Widget row = RK29_MenuRowKit.StampTile(m_wColDetail, label);
		if (!row)
			return null;

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId, e.m_sId);

		// a row of the optic seat says what its glass does in its bottom-left corner. The badge only said
		// which family a scope belongs to, and a 6x fixed and a 3-12x variable badge identically. Read
		// off the prefab, so it is right for glass nobody has written a line of config about.
		if (g.m_bIsOpticsPoint)
			RK29_MenuRowKit.ShowZoomText(row, e.Picture());

		Light(row, current && current.m_sId == e.m_sId);

		RK29_MenuRowKit.FillPreview(row, e.Picture());
		RK29_MenuRowKit.FillGearSetIcon(row, e);

		// before the blocked return: a greyed row still wears its marks
		RK29_MenuRowKit.ShowEntryMarks(row, e, m_Menu.HoverTip(), m_aTips);

		// An attachment another of this kit's own picks rules out stays on screen - greyed, not
		// clickable, carrying the reason on hover. Taking it out of the list answered a question the
		// player never got to ask: the bayonet was simply gone, with nothing connecting that to the
		// suppressor just fitted.
		if (e.m_bBlocked)
		{
			row.SetOpacity(BLOCKED_DIM);
			RK29_MenuRowKit.MuteRowButtons(row);
			Tip(row.FindAnyWidget("RowButton"), RK29_MenuWords.BlockedTipOf(m_Edit.Groups(), g, e));
			return row;
		}

		ShowExclusionWarning(row, e.m_aExcludes);

		Attach(row, "RowButton", RK29_EMenuRowKind.DETAIL_ENTRY, stamped);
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
		int spend = m_Edit.SpendOf(g);

		array<ref RK29_LoadRun> runs = {};
		int capacity = LoadOrderCapacityOf(g);
		bool custom = capacity > 0 && RK29_LoadOrder.ReadRuns(g, m_Edit.Picks(), runs);

		RK29_ResolvedGroup loadedGroup = null;
		if (!custom)
			loadedGroup = m_Edit.LoadedSiblingOf(g);
		string loadedId = m_Edit.SeatedIdOf(loadedGroup);

		array<RK29_ResolvedEntry> rows = {};
		CollectRows(g, rows);
		foreach (RK29_ResolvedEntry e : rows)
		{
			if (!RK29_EntryItem.Cast(e.m_Def))
				continue;

			RK29_CountRowBounds bounds = new RK29_CountRowBounds();
			bounds.m_iCurrent = m_Edit.CountOf(g, e);
			bounds.m_iSpend = spend;
			bounds.m_bPinned = e.IsPinned();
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

		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		if (!setup)
			return 0;

		RK29_WeaponDef def = setup.m_Weapons.Find(g.m_sOwnerWeapon);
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

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId);
		Attach(header, "HeaderAction", RK29_EMenuRowKind.LOAD_ORDER_SWITCH, stamped);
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

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId, each.m_sEntry, run);

		RK29_WidgetUtil.SetText(row, "RunIndex", (run + 1).ToString());
		RK29_WidgetUtil.SetText(row, "RowName", e.Label());
		StampCountRowPicture(row, g, e);
		RK29_MenuRowKit.ShowMoreHint(row, RunShellChoices(g) - 1);
		Attach(row, "RunShell", RK29_EMenuRowKind.ATTACHMENT_FOLD, stamped);

		if (!RK29_LoadOrder.IsLeadRun(runs, run))
		{
			StampCountCell(row, RK29_LoadOrder.RestLength(runs, capacity), true, stamped);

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
		StampCountCell(row, each.m_iLength, false, stamped);
		RK29_MenuRowKit.DimStepper(row, "BtnMinus", each.m_iLength > 1);
		RK29_MenuRowKit.DimStepper(row, "BtnPlus", each.m_iLength < max);

		Attach(row, "BtnMinus", RK29_EMenuRowKind.COUNT_MINUS, stamped);
		Attach(row, "BtnPlus", RK29_EMenuRowKind.COUNT_PLUS, stamped);
		Attach(row, "BtnRemove", RK29_EMenuRowKind.RUN_REMOVE, stamped);

		Tip(row.FindAnyWidget("BtnMinus"), "Min: 1");

		Tip(row.FindAnyWidget("BtnPlus"), "Max: " + max.ToString());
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

			RK29_WidgetUtil.SetText(row, "RowName", e.Label());
			RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId, e.m_sId, run);
			Light(row, e.m_sId == current);
			Attach(row, "RowButton", RK29_EMenuRowKind.DETAIL_ENTRY, stamped);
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

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId);
		Attach(row, "BtnAdd", RK29_EMenuRowKind.RUN_ADD, stamped);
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
		int seated = RK29_LoadOrder.EntryIndexOf(g, m_Edit.SeatedIdOf(m_Edit.LoadedSiblingOf(g)));
		RK29_LoadOrder.Shortfalls(g, carried, seated, runs, capacity, shortBy);

		foreach (int i, int missing : shortBy)
		{
			if (missing <= 0 || !g.m_aEntries.IsIndexValid(i) || !g.m_aEntries[i])
				continue;

			outLines.Insert(RK29_LoadOrder.ShortfallLine(g.m_aEntries[i].Label(), missing));
		}
	}

	//------------------------------------------------------------------------------------------------
	void LoadOrderShortfallLines(notnull RK29_ResolvedGroup g, notnull array<string> outLines)
	{
		int capacity = LoadOrderCapacityOf(g);
		array<ref RK29_LoadRun> runs = {};
		if (capacity <= 0 || !RK29_LoadOrder.ReadRuns(g, m_Edit.Picks(), runs))
			return;

		array<int> carried = {};
		CarriedOf(g, carried);
		ShortfallLines(g, runs, carried, capacity, outLines);
	}

	//------------------------------------------------------------------------------------------------
	protected void CarriedOf(notnull RK29_ResolvedGroup g, notnull array<int> outCarried)
	{
		int overspend;
		RK29_GroupAnswer.ResolveCounts(g, m_Edit.Picks(), outCarried, overspend);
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

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId, e.m_sId);

		RK29_WidgetUtil.SetText(row, "RowName", e.Label());
		StampCountRowPicture(row, g, e);

		// before the blocked return: a greyed row still wears its marks
		RK29_MenuRowKit.ShowEntryMarks(row, e, m_Menu.HoverTip(), m_aTips);

		// A COUNTED row can be ruled out too, and for a long time nothing said so: the flag was only ever
		// read on the exclusive rows, so a blocked magazine or grenade greyed nowhere and was issued
		// anyway. PickedCount already answers zero, so the row states zero and the steppers go.
		if (bounds.m_bBlocked)
		{
			row.SetOpacity(BLOCKED_DIM);
			StampCountCell(row, 0, true, stamped);
			RK29_MenuRowKit.StripStepperColumns(row);
			RK29_MenuRowKit.MuteRowButtons(row);
			Tip(row, RK29_MenuWords.BlockedTipOf(m_Edit.Groups(), g, e));
			return;
		}

		ShowExclusionWarning(row, e.m_aExcludes);

		// a pinned row still has to say how many it issues; StampCountCell picks which widget states it
		StampCountCell(row, bounds.m_iCurrent, bounds.m_bPinned, stamped);

		// what one of this row costs the section budget rides the number it is spent on, pinned or not;
		// an unbudgeted group has no supplies to name and gets no tip at all
		if (g.m_eKind == RK29_EChoiceKind.BUDGETED && g.m_iBudget > 0)
		{
			Tip(row.FindAnyWidget("RowCountSize"), RK29_MenuWords.CostTipOf(e), true);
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
			StampCountSteppers(row, g, e, bounds, stamped);
		}

		// the chambering question survives the pin: which magazine the gun starts on is a separate choice
		StampLoadedToggle(row, bounds.m_LoadedGroup, bounds.m_bLoaded, bounds.m_iCurrent, stamped);
	}

	//------------------------------------------------------------------------------------------------
	//! One resolution, then one of two ways of picturing it: a magazine is marked with the ammo
	//! glyphs it carries, everything else gets the item's own render. Never both - the glyphs already
	//! say it.
	protected void StampCountRowPicture(notnull Widget row, notnull RK29_ResolvedGroup g,
		notnull RK29_ResolvedEntry e)
	{
		ResourceName itemPrefab = e.Picture();
		int ammoFlags = RK29_AmmoGlyphs.FlagsOf(itemPrefab);
		if (ammoFlags == 0)
		{
			RK29_MenuRowKit.StampItemPreview(row, itemPrefab);
			return;
		}

		// the empty prefab hides the render's column whole rather than leaving 40px open for nothing
		RK29_MenuRowKit.StampItemPreview(row, ResourceName.Empty);
		RK29_AmmoGlyphs.Stamp(row, ammoFlags);
	}

	//------------------------------------------------------------------------------------------------
	//! The two steppers of an adjustable count row: each greyed at the bound it is standing on, each
	//! naming that bound on hover. The greying and the sentence explaining it are read off the same
	//! bounds in the same method, so they cannot disagree about which limit is in the way.
	protected void StampCountSteppers(notnull Widget row, notnull RK29_ResolvedGroup g,
		notnull RK29_ResolvedEntry e, notnull RK29_CountRowBounds bounds,
		notnull RK29_MenuRowRef stamped)
	{
		RK29_MenuRowKit.DimStepper(row, "BtnMinus", bounds.m_iCurrent > e.Floor());
		RK29_MenuRowKit.DimStepper(row, "BtnPlus",
			RK29_MenuRowKit.CanAddOne(g, e, bounds.m_iCurrent, bounds.m_iSpend));

		Attach(row, "BtnMinus", RK29_EMenuRowKind.COUNT_MINUS, stamped);
		Attach(row, "BtnPlus", RK29_EMenuRowKind.COUNT_PLUS, stamped);

		// the tips go into the same store as the handlers, so a detail rebuild frees both together
		Tip(row.FindAnyWidget("BtnMinus"), RK29_MenuWords.MinusTipOf(e));

		Widget plus = row.FindAnyWidget("BtnPlus");
		if (!plus)
			return;

		// the row's own cap wins when both bind: raising the budget cannot help a row on its ceiling
		if (bounds.m_iCurrent < e.Ceiling()
			&& RK29_MenuRowKit.BudgetBlocksAdd(g, e, bounds.m_iSpend))
			Tip(plus, TIP_EXCEEDS_ALLOWED, true);
		else
			Tip(plus, RK29_MenuWords.PlusTipOf(e));
	}

	//------------------------------------------------------------------------------------------------
	//! The number column of one count row, in whichever of its two forms this row can use: a plain
	//! RichText, all a pinned row can be given, or the edit box, which is the count display on a
	//! changeable row. Exactly one is ever visible. What the number means in either form is the
	//! stored total, the seated magazine included - moving the LOADED mark changes nothing the kit
	//! carries, and a LOADED row reading 0 means the gun starts empty.
	protected void StampCountCell(notnull Widget row, int current, bool pinned,
		RK29_MenuRowRef stamped)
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

		RK29_MenuEditHandler.Write(edit, current.ToString());

		AttachEdit(edit, COUNT_EDIT_MAX_CHARS, stamped);
	}

	//------------------------------------------------------------------------------------------------
	//! The LOADED toggle on one counted row: lit on the entry the gun is seated with, dim on the
	//! others, clickable while the loaded sibling has more than one answer. No sibling means no
	//! toggle (see RK29_LoadedChamber.LoadedSiblingOf); a one-answer sibling lights but takes no handler. The count does not
	//! gate the mark - which row wears it is SeatedLoadedEntry's answer, not this stamp's - it only
	//! colors it, amber for a seated round the kit carries and red for a chamber with nothing left.
	protected void StampLoadedToggle(notnull Widget row, RK29_ResolvedGroup loadedGroup,
		bool isLoaded, int count, notnull RK29_MenuRowRef stamped)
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

		Light(row, isLoaded, "BtnLoaded", "LoadedBg");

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

		if (loadedGroup.AnswerCount() > 1)
			Attach(row, "BtnLoaded", RK29_EMenuRowKind.LOADED_TOGGLE, stamped);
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
		outSupply.m_iSpend = m_Edit.SpendOf(g);
		outSupply.m_iMin = g.m_iBudgetMin;
		outSupply.m_iMax = g.m_iBudget;
		return g.m_sDisplayName;
	}

	//------------------------------------------------------------------------------------------------
	//! A folded group's tile: that group unfolds in place and everything else on the panel folds, the
	//! weapon list included. Nothing is picked, so only the detail column moves. Set rather than
	//! toggled - the tile exists only while the group is folded, and picking any row of the list it
	//! opened is what folds it again, in OnDetailClicked.
	protected void OnAttachmentGroupClicked(notnull RK29_MenuRowRef stamped)
	{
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
	protected void OnLoadOrderSwitch(notnull RK29_MenuRowRef stamped)
	{
		RK29_ResolvedGroup g = m_Edit.Group(stamped.m_sGroup);
		if (!g)
			return;

		array<ref RK29_LoadRun> runs = {};
		bool custom = RK29_LoadOrder.ReadRuns(g, m_Edit.Picks(), runs);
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
	protected void OnRunAdd(notnull RK29_MenuRowRef stamped)
	{
		array<ref RK29_LoadRun> runs = {};
		RK29_ResolvedGroup g = RunGroupOf(stamped, runs);
		if (!g || !RK29_LoadOrder.CanAddRun(runs, LoadOrderCapacityOf(g)))
			return;

		RK29_LoadOrder.AddRun(g, runs);
		m_sOpenAttachmentGroup = "";
		CommitRuns(g, runs);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRunRemove(notnull RK29_MenuRowRef stamped)
	{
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
			RK29_MenuEditHandler.Write(edit, current.ToString());
			return;
		}

		int max = RunMaxOf(g, runs, stamped.m_iRun);
		int next = Math.ClampInt(typed.ToInt(), 1, max);
		if (next == current)
		{
			RK29_MenuEditHandler.Write(edit, current.ToString());
			return;
		}

		runs[stamped.m_iRun].m_iLength = next;
		RK29_LoadOrder.WriteRuns(m_Edit.Picks(), g.m_sId, runs);
		m_Menu.QueuePickChanged();
	}

	//------------------------------------------------------------------------------------------------
	protected RK29_ResolvedGroup RunGroupOf(notnull RK29_MenuRowRef stamped, notnull array<ref RK29_LoadRun> outRuns)
	{
		RK29_ResolvedGroup g = m_Edit.Group(stamped.m_sGroup);
		if (!g || !RK29_LoadOrder.ReadRuns(g, m_Edit.Picks(), outRuns))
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
		RK29_ResolvedEntry seed = g.FindEntry(m_Edit.SeatedIdOf(m_Edit.LoadedSiblingOf(g)));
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
		RK29_LoadOrder.WriteRuns(m_Edit.Picks(), g.m_sId, runs);
		m_Menu.AfterPickChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! The pick lands on the ammo group's loaded sibling, naming the entry this row is for; the
	//! ordinary pick path rebuilds from there, which moves the mark onto the row just clicked.
	protected void OnLoadedToggle(notnull RK29_MenuRowRef stamped)
	{
		RK29_ResolvedGroup g = m_Edit.Group(stamped.m_sGroup);
		if (!g)
			return;

		RK29_ResolvedGroup loaded = m_Edit.LoadedSiblingOf(g);
		if (!loaded)
			return;

		RK29_ResolvedEntry clicked = loaded.FindEntry(stamped.m_sEntry);
		if (!clicked)
			return;

		m_Edit.PickLoaded(loaded, clicked);
		m_Menu.AfterPickChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! Unfolds this weapon group's entries in place, and folds them away again; nothing is picked, so
	//! only the detail column moves. Whatever group of the gun was unfolded folds with it either way
	//! round: opening cannot leave a seat of the old gun standing open, and closing must not leave
	//! one seat marked open on a panel that is going back to showing every seat folded.
	protected void ToggleHostList()
	{
		m_bHostListOpen = !m_bHostListOpen;
		m_sOpenAttachmentGroup = "";
		BuildDetail();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnDetailClicked(notnull RK29_MenuRowRef stamped)
	{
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

		m_Edit.Pick(groupId, entryId);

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
		RK29_ResolvedGroup picked = m_Edit.Group(groupId);
		if (picked && (picked.IsClothingGroup() || picked.IsGarmentAttachmentGroup())
			&& !RK29_MenuRowKit.SlotHostsAttachment(m_Edit.Groups(), GarmentSlotOf(picked))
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
	//! Client-side clamp only: the resolver clamps again on every read, and the server re-clamps the
	//! parsed picks against its own offer. `step` is the button's direction, one either way; a held
	//! modifier scales it (Shift five, Ctrl ten) and the same bounds then clamp the whole stride, so
	//! a big step near a limit lands on the limit rather than being refused.
	protected void OnCountStep(notnull RK29_MenuRowRef stamped, int step)
	{
		if (stamped.m_iRun >= 0)
		{
			OnRunStep(stamped, step);
			return;
		}

		RK29_ResolvedGroup g = m_Edit.Group(stamped.m_sGroup);
		if (!g)
			return;

		RK29_ResolvedEntry e = g.FindEntry(stamped.m_sEntry);
		if (!e)
			return;

		// the authored floor and nothing else: a row the gun is loaded from may be stepped all the way to
		// zero, and the mark leaves it for whatever is still stocked - or the apply pass clears the muzzle,
		// which is also what an empty chamber the player asked for rides out on
		int low = e.Floor();
		int high = e.Ceiling();

		int current = m_Edit.CountOf(g, e);

		// the budget was the one bound this path never checked: DimStepper greys the plus but the button
		// stays clickable, so a budgeted group could be stepped to 6/5 - and the server, finding an
		// over-budget pick set, silently reset the whole kit to defaults. Checked only upwards, so a
		// group already over its budget can still be stepped back down - and a stride that would
		// overrun the budget stops at it
		int budgetHigh = m_Edit.BudgetCeilingOf(g, e, current);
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

		m_Edit.SetCount(g.m_sId, e.m_sId, next);
		m_Menu.AfterPickChanged();
	}

	//! Typing convenience aside, the same three bounds as a step. Anything but digits puts the box back.
	override void OnTyped(notnull EditBoxWidget edit, RK29_MenuRowRef stamped)
	{
		if (stamped.m_iRun >= 0)
		{
			OnRunEdited(stamped, edit);
			return;
		}

		RK29_ResolvedGroup g = m_Edit.Group(stamped.m_sGroup);
		if (!g)
			return;

		RK29_ResolvedEntry e = g.FindEntry(stamped.m_sEntry);
		if (!e)
			return;

		int current = m_Edit.CountOf(g, e);

		string typed = edit.GetText();
		typed = typed.Trim();
		if (!RK29_MenuRowKit.IsWholeNumber(typed))
		{
			RK29_MenuEditHandler.Write(edit, current.ToString());
			return;
		}

		int low = e.Floor();
		int high = e.Ceiling();

		int budgetHigh = m_Edit.BudgetCeilingOf(g, e, current);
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
			RK29_MenuEditHandler.Write(edit, current.ToString());
			return;
		}

		m_Edit.SetCount(g.m_sId, e.m_sId, next);
		// Next frame, not now: this runs inside the edit box's own change event, and the rebuild
		// destroys that box and frees the handler still on the stack. The Remove pairing with this
		// arm is RK29_LoadoutMenu.ReleaseBookkeeping's, not this class's.
		m_Menu.QueuePickChanged();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnRowClicked(RK29_EMenuRowKind kind, RK29_MenuRowRef stamped, int button)
	{
		if (!stamped)
			return;

		switch (kind)
		{
			case RK29_EMenuRowKind.DETAIL_ENTRY: OnDetailClicked(stamped); break;
			case RK29_EMenuRowKind.COUNT_MINUS: OnCountStep(stamped, -1); break;
			case RK29_EMenuRowKind.COUNT_PLUS: OnCountStep(stamped, 1); break;
			case RK29_EMenuRowKind.HOST_FOLD: ToggleHostList(); break;
			case RK29_EMenuRowKind.LOADED_TOGGLE: OnLoadedToggle(stamped); break;
			case RK29_EMenuRowKind.ATTACHMENT_FOLD: OnAttachmentGroupClicked(stamped); break;
			case RK29_EMenuRowKind.LOAD_ORDER_SWITCH: OnLoadOrderSwitch(stamped); break;
			case RK29_EMenuRowKind.RUN_ADD: OnRunAdd(stamped); break;
			case RK29_EMenuRowKind.RUN_REMOVE: OnRunRemove(stamped); break;
		}
	}
}
