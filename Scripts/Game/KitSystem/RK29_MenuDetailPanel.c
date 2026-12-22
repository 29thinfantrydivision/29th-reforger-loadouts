//------------------------------------------------------------------------------------------------
//! The detail band: the open tile's entries, as a weapon panel, an exclusive list or counted rows.
//! Holds three fold fields and the book indexing its stamped rows. The two writers are split by
//! question: the tile column decides which group is open, through SetOpenGroup,
//! SetSelectedWeaponGroup, ClearFold and ClearInnerFold; this panel decides how far it unfolds.
//------------------------------------------------------------------------------------------------
class RK29_MenuDetailPanel : RK29_MenuPanel
{

	protected static const string WEAPON_HEADER = "CHANGE WEAPON";

	protected ref RK29_MenuCountRows m_Counts = new RK29_MenuCountRows();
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

	override void Bind(notnull RK29_LoadoutMenu menu)
	{
		super.Bind(menu);
		m_Counts.Bind(menu);
	}

	//------------------------------------------------------------------------------------------------
	override void ForgetRows()
	{
		super.ForgetRows();
		m_Counts.ForgetRows();
	}

	//------------------------------------------------------------------------------------------------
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

	string OpenAttachmentGroup()
	{
		return m_sOpenAttachmentGroup;
	}

	//------------------------------------------------------------------------------------------------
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
		m_Counts.Build(m_wColDetail, g);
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
				m_Counts.Build(m_wColDetail, setGroup);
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
			ShowEntryMarks(row, m_Edit.Answer(g));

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
			m_Counts.Build(m_wColDetail, count);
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
			BuildExclusiveDetail(g);
			return;
		}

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
			chosen && g.IsMagnified(chosen),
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
		RK29_RowList.Collect(g, rows);
		RK29_Versions.Collapse(rows, current);
		foreach (RK29_ResolvedEntry e : rows)
		{
			Widget row = StampEntryRow(g, e, current);
			if (row && g.IsMagnified(e))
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
		ShowEntryMarks(row, e);

		if (e.m_bBlocked)
		{
			StampBlocked(row, row.FindAnyWidget("RowButton"), g, e);
			return row;
		}

		ShowExclusionWarning(row, e.m_aExcludes);

		Attach(row, "RowButton", RK29_EMenuRowKind.DETAIL_ENTRY, stamped);
		return row;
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
	override protected void OnRowClicked(RK29_EMenuRowKind kind, RK29_MenuRowRef stamped, int button)
	{
		if (!stamped)
			return;

		switch (kind)
		{
			case RK29_EMenuRowKind.DETAIL_ENTRY: OnDetailClicked(stamped); break;
			case RK29_EMenuRowKind.HOST_FOLD: ToggleHostList(); break;
			case RK29_EMenuRowKind.ATTACHMENT_FOLD: OnAttachmentGroupClicked(stamped); break;
		}
	}
}
