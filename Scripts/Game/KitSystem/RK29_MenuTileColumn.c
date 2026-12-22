//------------------------------------------------------------------------------------------------
//! The left two columns: the faction's classes, and the chosen class's weapons and gear as tiles -
//! or, on the Appearance tab, what the soldier is wearing. Owns the books indexing its own stamped
//! rows; every pick it raises goes back through the menu.
//------------------------------------------------------------------------------------------------
class RK29_MenuTileColumn
{
	protected static const ResourceName SUMMARY_CHIP_LAYOUT = "{AB29C0FFEEB22410}UI/KitSystem/RK29_SummaryChip.layout";

	//! Must match TileRow.layout's authored HeightOverride - the weapon tiles take their height from
	//! it and StampSmallTile overrides the shorter Row.layout to it; disagreeing rows read as two
	//! lists.
	protected static const float TILE_ROW_HEIGHT = 64.0;

	//! Where the weapon tiles sit in the one order the whole column is placed by. A weapon group is
	//! ordered by the BODY SLOT it claimed, not by an authored number: the slot comes from the
	//! winning gun's prefab, so a kit that swaps its rifle keeps PRIMARY above SIDEARM for free and
	//! no kit has to author an order on its weapon groups. This band is what places that block
	//! against everything else - a group authored BELOW it sits above the weapons, and 0 and up
	//! sits below, which is where every unauthored group already lands.
	protected static const int WEAPON_BAND = -50;

	//! The slotless sink, one past the sidearm. Without it a weapon group that claimed no slot takes
	//! ClaimedSlotOf's NO_SLOT (9999) into the sum and sorts under the gear instead of after the
	//! guns.
	protected static const int WEAPON_BAND_SINK = 3;
	protected Widget m_wColClasses;
	protected Widget m_wColTiles;

	// stamped-row bookkeeping, index-parallel with the widgets in each column. A tile stands for a
	// whole group, a detail row for one entry of one - see RK29_MenuDetailPanel.PushDetailRow for
	// the index invariant.
	protected ref array<string> m_aTileGroup = {};

	// handlers are not owned by the widgets they are added to - one array per column, so a rebuild of
	// one column cannot free the handlers still live on another
	protected ref array<ref RK29_LoadoutRowHandler> m_aClassHandlers = {};
	protected ref array<ref RK29_LoadoutRowHandler> m_aTileHandlers = {};
	protected ref array<ref RK29_LoadoutRowHandler> m_aModeHandlers = {};
	protected ref array<ref RK29_HoverTipHandler> m_aTileTipHandlers = {};
	protected bool m_bAppearance;

	//! Worn order, not resolve order. Index-parallel: slot i is captioned by caption i.
	protected static ref array<string> s_aWornSlots = {
		"Hat", "Jacket", "ArmoredVest", "Vest", "Back", "HandWear", "Pants", "Boots"};
	protected static ref array<string> s_aWornCaptions = {
		"HELMET", "JACKET", "BODY ARMOUR", "VEST", "BACKPACK", "GLOVES", "TROUSERS", "BOOTS"};

	//! Not a ref: the menu owns this panel, and a reference back would be an unfreeable cycle.
	protected RK29_LoadoutMenu m_Menu;

	//------------------------------------------------------------------------------------------------
	static bool IsWornSlot(string slot)
	{
		return s_aWornSlots.Contains(slot);
	}

	//------------------------------------------------------------------------------------------------
	void Init(RK29_LoadoutMenu menu, Widget colClasses, Widget colTiles)
	{
		m_Menu = menu;
		m_wColClasses = colClasses;
		m_wColTiles = colTiles;

		// bound once, unlike every other handler in this menu: the tabs are authored in the layout rather
		// than stamped per rebuild, so they outlive the columns they switch
		m_Menu.AttachHandler(m_Menu.Root(), "BtnModeLoadout", RK29_EMenuRowKind.MODE_TAB, 0,
			m_aModeHandlers);
		m_Menu.AttachHandler(m_Menu.Root(), "BtnModeAppearance", RK29_EMenuRowKind.MODE_TAB, 1,
			m_aModeHandlers);
	}

	//------------------------------------------------------------------------------------------------
	void Release()
	{
		m_aClassHandlers.Clear();
		m_aTileHandlers.Clear();
		m_aTileTipHandlers.Clear();
		m_aModeHandlers.Clear();
		m_aTileGroup.Clear();

		m_wColClasses = null;
		m_wColTiles = null;
	}

	//============================================================================================
	// Columns
	//============================================================================================
	//------------------------------------------------------------------------------------------------
	void BuildClassColumn()
	{
		if (!m_wColClasses)
			return;

		RK29_WidgetUtil.ClearChildren(m_wColClasses);
		m_aClassHandlers.Clear();

		foreach (int i, RK29_ClassSetup cls : m_Menu.Classes())
		{
			if (!cls)
				continue;

			Widget row = GetGame().GetWorkspace().CreateWidgets(RK29_MenuRowKit.ROW_LAYOUT, m_wColClasses);
			if (!row)
				continue;
			RK29_MenuRowKit.TrimRowColumns(row);

			string label = cls.m_sDisplayName;
			if (label == "")
				label = cls.m_sKitName;

			RK29_WidgetUtil.SetText(row, "RowName", label);
			m_Menu.SetPlateToggled(row, "RowButton", "RowBg", i == m_Menu.ClassIndex());

			StampClassIcon(row, cls);
			m_Menu.AttachHandler(row, "RowButton", RK29_EMenuRowKind.CLASS_ROW, i, m_aClassHandlers);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StampClassIcon(notnull Widget row, notnull RK29_ClassSetup cls)
	{
		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (!mgr)
			return;

		RK29_KitStruct kit = mgr.KitByName(cls.m_sKitName);
		if (!kit || !kit.m_UIInfo)
			return;

		ImageWidget icon = ImageWidget.Cast(row.FindAnyWidget("RowIcon"));
		if (!icon)
			return;

		RK29_KitHud.SetKitIcon(kit, icon);
	}

	//------------------------------------------------------------------------------------------------
	//! The tile column reads as the kit's weapon slots in body-slot order: a caption naming the slot
	//! the kit will actually dress, then a tile carrying that weapon's picture and name - both off
	//! the resolver's own claiming. What a weapon owns is not a tile: it lives in the panel the tile
	//! opens.
	void BuildTiles()
	{
		if (!m_wColTiles)
			return;

		m_Menu.HoverTip().HideHoverTip();
		RK29_WidgetUtil.ClearChildren(m_wColTiles);
		m_aTileGroup.Clear();
		m_aTileHandlers.Clear();
		m_aTileTipHandlers.Clear();

		UpdateModeTabs();
		if (m_bAppearance)
		{
			BuildAppearanceTiles();
			return;
		}

		// one list and one order: a weapon group is placed by its slot inside WEAPON_BAND and
		// everything else by its place in m_aSectionOrder, so a group that governs what sits under
		// it can be named above the guns instead of being stuck below them by the stamping order
		array<RK29_ResolvedGroup> tiles = {};
		foreach (RK29_ResolvedGroup g : m_Menu.Offer())
		{
			// a gun's groups and a gear set's are edited in its panel, never on a tile of their own
			if (!g || g.m_sOwnerWeapon != "" || g.m_sOwnerGearSet != "")
				continue;

			tiles.Insert(g);
		}

		map<string, int> slots = new map<string, int>();
		BuildWeaponSlotMap(slots);
		SortTiles(tiles, slots);

		foreach (RK29_ResolvedGroup g : tiles)
		{
			if (g.IsWeaponGroup())
			{
				int slot = RK29_MenuRowKit.ClaimedSlotOf(g, slots);

				// the padlock rides the caption - "PRIMARY [lock]" - and not the tile under it: what is locked
				// is the whole slot, which the caption names, while the tile is busy naming the gun
				RK29_MenuRowKit.StampHeader(m_wColTiles, RK29_MenuRowKit.SlotCaptionOf(slot),
					RK29_MenuRowKit.LockFlag(WeaponTileLocked(g)));
				StampWeaponTile(g, slot);
				continue;
			}

			// a garment group belongs to the other tab, never to both, and so does the face under them
			if (g.IsClothingGroup() || g.IsFacePaintGroup())
				continue;

			// what seats on a garment is edited under that garment, on the other tab. A group notable
			// enough to be named here too gets one line pointing at it - see StampGarmentLink - and
			// every other one is simply absent from this column, not hidden from the player: its home
			// is the garment's panel either way.
			if (g.IsGarmentAttachmentGroup())
			{
				if (g.m_bSignpostInLoadout)
					StampGarmentLink(g);

				continue;
			}

			StampSmallTile(g);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! What the character is wearing, one row per garment slot. Driven by the resolved kit rather
	//! than by the offer, because most slots have no choice group at all - helmet, jacket, trousers
	//! and boots are block clothing. A slot that does have a group opens in the detail pane like any
	//! tile.
	protected void BuildAppearanceTiles()
	{
		for (int i = 0, n = s_aWornSlots.Count(); i < n; i++)
		{
			string slot = s_aWornSlots[i];

			RK29_ResolvedGroup g = null;
			// the whole offer, not the kit-level rest: a vest a gun brings with it owns the slot too
			foreach (RK29_ResolvedGroup candidate : m_Menu.Offer())
			{
				if (candidate && candidate.IsClothingGroup() && candidate.m_sWornSlot == slot)
				{
					g = candidate;
					break;
				}
			}

			StampWornTile(slot, s_aWornCaptions[i], g);

			// worn order: the face comes after what sits on the head
			if (slot == "Hat")
				StampFacePaintTile();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The face paint row, on every class: one that is offered no pattern wears the padlock over
	//! "None" exactly as a block-clothing slot wears it over its garment, so the row means the same
	//! thing wherever it is read. No picture - a pattern is a material on the head, not a prefab.
	protected void StampFacePaintTile()
	{
		RK29_ResolvedGroup g = null;
		foreach (RK29_ResolvedGroup candidate : m_Menu.Offer())
		{
			if (candidate && candidate.IsFacePaintGroup())
			{
				g = candidate;
				break;
			}
		}
		bool locked = !g || RK29_MenuRowKit.GroupFullyPinned(g);

		RK29_MenuRowKit.StampHeader(m_wColTiles, "FACE PAINT", RK29_MenuRowKit.LockFlag(locked));

		string label = "None";
		if (g)
			label = m_Menu.ExclusiveTileSummary(g);

		Widget row = RK29_MenuRowKit.StampTile(m_wColTiles, label);
		if (!row)
			return;

		if (g)
			StampEntryMarks(row, g);

		if (locked)
			return;

		int index = m_aTileGroup.Count();
		m_aTileGroup.Insert(g.m_sId);

		m_Menu.SetPlateToggled(row, "RowButton", "RowBg", m_Menu.Detail().OpenGroup() == g.m_sId);
		RK29_MenuRowKit.ShowMoreHint(row, RK29_MenuRowKit.SelectableCount(g) - 1);

		m_Menu.AttachHandler(row, "RowButton", RK29_EMenuRowKind.TILE, index, m_aTileHandlers);
	}

	//------------------------------------------------------------------------------------------------
	//! One garment slot, whether or not it is a choice. TILE_ROW_LAYOUT and not the small gear row
	//! because it is the one carrying an ItemPreviewWidget. Picture and name come from the resolved
	//! kit: for six of the seven slots there is no group to ask.
	protected void StampWornTile(string slot, string caption, RK29_ResolvedGroup g)
	{
		// something seating on this garment is a second reason the slot opens, and so a second reason it
		// must not wear the padlock: a class offered one helmet still chooses what rides on it
		bool hosts = RK29_MenuRowKit.SlotHostsAttachment(m_Menu.Offer(), slot);
		bool opens = hosts || (g && g.WornBarred());

		// no group means nothing to open, one answer means nothing to change - to a player both are the
		// same fact, so both wear the padlock
		RK29_MenuRowKit.StampHeader(m_wColTiles, caption,
			RK29_MenuRowKit.LockFlag(!opens && (!g || RK29_MenuRowKit.GroupFullyPinned(g))));

		ResourceName garment;
		if (m_Menu.PreviewKit())
			m_Menu.PreviewKit().m_mClothing.Find(slot, garment);

		string label = "None";
		if (garment != ResourceName.Empty)
		{
			label = RK29_ItemNames.Get(garment);
			if (label == "")
				label = FilePath.StripPath(garment);
		}

		Widget row = RK29_MenuRowKit.StampTile(m_wColTiles, label);
		if (!row)
			return;

		// the garment as worn rather than as authored, so a helmet pictures the night vision seated on
		// it - the same reason a weapon tile points at the mannequin's own gun rather than at a prefab.
		// No mannequin, or a slot it did not dress, falls back to the prefab.
		IEntity onBody = m_Menu.Mannequin().GarmentAt(slot);
		if (onBody)
			RK29_MenuRowKit.FillPreviewEntity(row, onBody);
		else
			RK29_MenuRowKit.FillPreview(row, garment);

		if (g)
			StampEntryMarks(row, g);

		// what the tile opens: this slot's own garment group, or - for a slot dressed by block clothing
		// that something still seats on - that attachment, which then has no host section to open under
		RK29_ResolvedGroup opener = g;
		if (!opener)
			opener = RK29_MenuRowKit.HostedAttachmentOn(m_Menu.Offer(), slot);

		if (!opener)
			return;

		int index = m_aTileGroup.Count();
		m_aTileGroup.Insert(opener.m_sId);

		m_Menu.SetPlateToggled(row, "RowButton", "RowBg", m_Menu.Detail().OpenGroup() == opener.m_sId);

		// "+2 more", the same door the folded tiles carry. Without it a backpack slot offering four bags
		// looks exactly like the boots, which offer none. Counted over the garments alone: what seats on
		// them is a section of the panel this opens, not another answer to which garment to wear.
		if (g)
		{
			int more = RK29_MenuRowKit.SelectableRowCount(g) - 1;
			if (more == 0)
				more = RK29_MenuRowKit.SelectableCount(g) - 1;

			RK29_MenuRowKit.ShowMoreHint(row, more);
		}

		// and a padlocked slot does not open at all: six of these slots have no group and have never been
		// clickable, so a seventh wearing the same lock and still opening makes the lock mean nothing
		if (!opens && RK29_MenuRowKit.GroupFullyPinned(opener))
			return;

		m_Menu.AttachHandler(row, "RowButton", RK29_EMenuRowKind.TILE, index, m_aTileHandlers);
	}

	//------------------------------------------------------------------------------------------------
	//! Flipping the tab changes what the column shows and nothing about the kit. The open detail
	//! panel belongs to the tab being left, so it closes on the way through.
	void OnModeClicked(int index)
	{
		bool want = index == 1;
		if (want == m_bAppearance)
			return;

		m_bAppearance = want;
		m_Menu.Detail().ClearFold();

		// BuildTiles stamps the lit tab itself
		BuildTiles();
		m_Menu.Detail().BuildDetail();
	}

	//------------------------------------------------------------------------------------------------
	//! The lit tab. Authored visible so the bar reads correctly before the first click.
	protected void UpdateModeTabs()
	{
		if (!m_Menu.Root())
			return;

		m_Menu.SetPlateToggled(m_Menu.Root(), "BtnModeLoadout", "ModeLoadoutBg", !m_bAppearance);
		m_Menu.SetPlateToggled(m_Menu.Root(), "BtnModeAppearance", "ModeAppearanceBg", m_bAppearance);
	}

	//------------------------------------------------------------------------------------------------
	//! Which body slot each weapon group's current pick claims; the captions and the column order are
	//! drawn off this, not off display order. One call to RK29_KitResolve.BuildWeaponSlotMap - the
	//! very claiming Apply does - because a copy of those rules can drift while both still compile.
	//! An absent group (unresolvable, or no setup yet) is read as the NO_SLOT sink by ClaimedSlotOf.
	//! Bare answers included: a slot the player emptied keeps its caption and its place in the
	//! column rather than dropping to the bottom as an unnamed "WEAPON".
	protected void BuildWeaponSlotMap(notnull map<string, int> outSlots)
	{
		RK29_KitSetup setup = RK29_MenuRowKit.Setup();
		if (!setup)
			return;

		RK29_KitResolve.BuildWeaponSlotMap(m_Menu.Offer(), m_Menu.Picks(), setup, m_Menu.FactionKey(),
			outSlots, null, true);
	}

	//------------------------------------------------------------------------------------------------
	//! The offer split two ways: kit-level weapon groups and the kit-level rest, offer order kept
	//! inside each. A group a weapon owns falls into neither and is skipped - the weapon panel reads
	//! those off the offer itself, keyed by the weapon its open group resolves to.
	//! Where one tile sits in the column: a weapon group by the body slot it claimed, inside
	//! WEAPON_BAND; everything else by its place in m_aSectionOrder. Deliberately NOT written back
	//! onto m_iPlace - the detail column reads that for its own sections, and a group means one
	//! thing there and another here.
	protected int TileOrderOf(RK29_ResolvedGroup g, notnull map<string, int> slots)
	{
		if (!g)
			return 0;

		if (!g.IsWeaponGroup())
			return g.m_iPlace;

		int slot = RK29_MenuRowKit.ClaimedSlotOf(g, slots);
		if (slot < 0 || slot > WEAPON_BAND_SINK)
			slot = WEAPON_BAND_SINK;

		return WEAPON_BAND + slot;
	}

	//------------------------------------------------------------------------------------------------
	//! Body-slot order for the guns - primary, secondary, sidearm, then whatever claimed no slot -
	//! and authored order for the rest, in one pass. Insertion sort because it is stable: groups
	//! sharing a number keep offer order instead of swapping per rebuild, the same reason
	//! RK29_KitResolve.SortOfferByPlace is one.
	protected void SortTiles(notnull array<RK29_ResolvedGroup> groups,
		notnull map<string, int> slots)
	{
		for (int i = 1, n = groups.Count(); i < n; i++)
		{
			RK29_ResolvedGroup moving = groups[i];
			int key = TileOrderOf(moving, slots);

			int j = i - 1;
			while (j >= 0 && TileOrderOf(groups[j], slots) > key)
			{
				groups.Set(j + 1, groups[j]);
				j--;
			}
			groups.Set(j + 1, moving);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One weapon tile, under the caption naming the slot it fills; clicking it opens that weapon's
	//! panel. It pictures the gun as configured by pointing at the mannequin's own weapon, dressed by
	//! DressMannequin before this column is stamped. No second gun is spawned and no tile claims the
	//! one it draws: one entity in several preview widgets is vanilla's own pattern
	//! (SCR_InventoryMenuUI:751-753, SCR_InventorySlotUI:358). No mannequin falls back to the prefab.
	protected void StampWeaponTile(notnull RK29_ResolvedGroup g, int slot)
	{
		Widget row = RK29_MenuRowKit.StampTile(m_wColTiles, m_Menu.WeaponLabelOf(g));
		if (!row)
			return;

		int index = m_aTileGroup.Count();
		m_aTileGroup.Insert(g.m_sId);

		m_Menu.SetPlateToggled(row, "RowButton", "RowBg",
			m_Menu.Detail().SelectedWeaponGroup() == g.m_sId || m_Menu.Detail().OpenGroup() == g.m_sId);

		IEntity onBody = m_Menu.Mannequin().WeaponAt(slot);
		if (onBody)
			RK29_MenuRowKit.FillPreviewEntity(row, onBody);
		else
			RK29_MenuRowKit.FillPreview(row, m_Menu.ResolvedWeaponPrefabOf(g));

		// the glass lives two panels deeper; on the tile it is the one thing worth saying about a gun
		// without opening it. Right end of the row line, opposite the spare count over the render.
		if (WeaponWearsMagnified(g))
			RK29_MenuRowKit.ShowMagnifiedBadge(row, "RowMagIconRight");

		StampSpareMagCount(row, slot);
		StampEntryMarks(row, g);

		m_Menu.AttachHandler(row, "RowButton", RK29_EMenuRowKind.TILE, index, m_aTileHandlers);
	}

	//------------------------------------------------------------------------------------------------
	//! The marks on a tile summarising a group, worn while something the group currently holds carries
	//! them: the standing answer of an EXCLUSIVE group, any row above zero of a counted one. A counted
	//! group holding several badged rows shows the first in list order - a tile has one badge cell.
	//! PickedEntry and PickedCount, the reads the tile's own name and chips are drawn off, so a mark
	//! cannot name something the tile is not showing.
	protected void StampEntryMarks(notnull Widget row, notnull RK29_ResolvedGroup g)
	{
		if (g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
		{
			RK29_MenuRowKit.ShowEntryMarks(row, RK29_KitResolve.PickedEntry(g, m_Menu.Picks()),
				m_Menu.HoverTip(), m_aTileTipHandlers);
			return;
		}

		bool donorOnly;
		RK29_EBadge badge = RK29_EBadge.NONE;
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			bool entryDonorOnly = RK29_MenuRowKit.IsDonorOnly(e);
			RK29_EBadge entryBadge = RK29_MenuRowKit.BadgeOf(e);
			if (!entryDonorOnly && entryBadge == RK29_EBadge.NONE)
				continue;

			if (RK29_KitResolve.PickedCount(g, e, m_Menu.Picks()) <= 0)
				continue;

			if (entryDonorOnly)
				donorOnly = true;

			if (badge == RK29_EBadge.NONE)
				badge = entryBadge;
		}

		if (donorOnly)
			RK29_MenuRowKit.ShowDonorBar(row, m_Menu.HoverTip(), m_aTileTipHandlers);

		RK29_MenuRowKit.ShowBadge(row, badge, m_Menu.HoverTip(), m_aTileTipHandlers);
	}

	//------------------------------------------------------------------------------------------------
	//! Spare magazines for this gun, read the way vanilla's inventory reads them: off the live weapon
	//! rather than the config - the mannequin is the entity carrying the real kit, and
	//! SCR_InventorySlotUI asks the same two questions of it. No spare arithmetic: the engine counts
	//! magazines that fit this weapon, so the chambered round and the underbarrel's 40mm are out.
	protected void StampSpareMagCount(notnull Widget row, int slot)
	{
		TextWidget countText = TextWidget.Cast(row.FindAnyWidget("RowSpareCount"));
		Widget ammoBox = row.FindAnyWidget("RowAmmoBox");
		if (!countText || !ammoBox)
			return;

		IEntity body = m_Menu.Mannequin().Body();
		IEntity weapon = m_Menu.Mannequin().WeaponAt(slot);
		if (!body || !weapon)
			return;

		BaseWeaponComponent weaponComp = BaseWeaponComponent.Cast(
			weapon.FindComponent(BaseWeaponComponent));
		if (!weaponComp)
			return;

		SCR_InventoryStorageManagerComponent manager = SCR_InventoryStorageManagerComponent.Cast(
			body.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!manager)
			return;

		// By muzzle, not by weapon: a rifle with a launcher under it is one weapon with two muzzles, and
		// the count the badge means is the rifle's
		int spares = 0;
		BaseMuzzleComponent countMuzzle = weaponComp.GetCurrentMuzzle();
		if (countMuzzle)
			spares = manager.GetMagazineCountByMuzzle(body, countMuzzle);
		else
			spares = manager.GetMagazineCountByWeapon(weaponComp);

		// vanilla hides the whole indicator at zero rather than writing "+0"
		if (spares <= 0)
			return;

		countText.SetText("+" + spares.ToString());
		StampMagGlyph(row, weaponComp);
		ammoBox.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	//! Straight off MuzzleUIInfo.m_MagIndicator - the same object and images SCR_InventorySlotUI
	//! loads. A muzzle that authors no indicator keeps the layout's default.
	protected void StampMagGlyph(notnull Widget row, notnull BaseWeaponComponent weaponComp)
	{
		BaseMuzzleComponent muzzle = weaponComp.GetCurrentMuzzle();
		if (!muzzle)
			return;

		MuzzleUIInfo info = MuzzleUIInfo.Cast(muzzle.GetUIInfo());
		if (!info || !info.m_MagIndicator)
			return;

		ResourceName imageset = info.m_MagIndicator.m_sImagesetIcons;
		if (imageset == ResourceName.Empty)
			return;

		ImageWidget outlineImg = ImageWidget.Cast(row.FindAnyWidget("RowMagOutline"));
		if (outlineImg && info.m_MagIndicator.m_sOutline != "")
			outlineImg.LoadImageFromSet(0, imageset, info.m_MagIndicator.m_sOutline);

		ImageWidget fillImg = ImageWidget.Cast(row.FindAnyWidget("RowMagFill"));
		if (!fillImg)
			return;

		// Not every indicator has a fill, and m_sProgress cannot be trusted to say so: it carries the
		// class default ("magazine-default-fill") whenever the config leaves it out. The RPG is exactly
		// that - m_sOutline "rocket-pg7vm", m_bProgressBar 0 - and drew a magazine box over its rocket.
		if (!info.m_MagIndicator.m_bProgressBar || info.m_MagIndicator.m_sProgress == "")
		{
			fillImg.SetVisible(false);
			return;
		}

		fillImg.SetVisible(true);
		fillImg.LoadImageFromSet(0, imageset, info.m_MagIndicator.m_sProgress);
		// the mask is per magazine too: the pistol's fill through the AK's alpha is a curved silhouette
		if (info.m_MagIndicator.m_sProgressAlphaMask != "")
			fillImg.LoadMaskFromSet(imageset, info.m_MagIndicator.m_sProgressAlphaMask);

		// Full, always: every magazine this menu issues is fresh. Vanilla drives this from rounds left.
		fillImg.SetMaskProgress(1.0);
	}

	//------------------------------------------------------------------------------------------------
	//! The group's own name, shouted the way the weapon slot captions are. A group that authored no
	//! display name is captioned by its id - a blank caption leaves whatever is under it unexplained.
	protected string SmallTileCaptionOf(notnull RK29_ResolvedGroup g)
	{
		string caption = g.m_sDisplayName;
		if (caption == "")
			caption = g.m_sId;

		return RK29_MenuRowKit.Upper(caption);
	}

	//------------------------------------------------------------------------------------------------
	//! Everything that is not a weapon: a caption naming the group (a label; only the row is a
	//! button), and under it one row carrying what the group gives the kit. An exclusive group reads
	//! as the one item it holds, pictured and named; a counted group reads as one chip per item.
	protected void StampSmallTile(notnull RK29_ResolvedGroup g)
	{
		// A group holding nothing has no picture to show and no chips to lay out: a caption over an
		// empty 64-pixel plate cost 92 to say nothing, which is what buried Medical below the fold on
		// any class carrying flares nobody took. The caption keeps its place and the plate under it
		// becomes one line naming how many answers are waiting; the tile comes back the moment the
		// group issues anything.
		if (TileIsEmpty(g))
		{
			StampEmptyGroupRow(g);
			return;
		}

		// a group that issues nothing adjustable wears its padlock on the caption - "GRENADES [lock]" -
		// which answers "why can't I change any of this" before the tile is opened. It still opens,
		// unlike a padlocked garment slot: behind the click are rows naming items this tile only
		// summarises.
		RK29_MenuRowKit.StampHeader(m_wColTiles, SmallTileCaptionOf(g),
			RK29_MenuRowKit.LockFlag(SmallTileLocked(g)));

		// One answer gets the row that can picture it. An exclusive group holds a single item and so
		// reads exactly like a garment slot; StampWornTile takes TILE_ROW_LAYOUT for the same reason,
		// it being the row carrying an ItemPreviewWidget. A COUNTED group cannot: its summary is a
		// strip of chips, and Row.layout is the one authored to hold them.
		Widget row;
		if (g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
		{
			row = RK29_MenuRowKit.StampTile(m_wColTiles, m_Menu.ExclusiveTileSummary(g));
			if (!row)
				return;

			// an unpicked group hands the same empty a bare garment slot does
			RK29_MenuRowKit.FillPreview(row, m_Menu.ExclusiveTilePreview(g));
			RK29_MenuRowKit.FillGearSetIcon(row, RK29_KitResolve.PickedEntry(g, m_Menu.Picks()));
		}
		else
		{
			row = GetGame().GetWorkspace().CreateWidgets(RK29_MenuRowKit.ROW_LAYOUT, m_wColTiles);
			if (!row)
				return;

			// Row.layout is authored 40 tall against the weapon tiles' TileRow 64, which stepped the
			// column down at Medical. Its root SizeLayout authors AllowHeightOverride, so the row is
			// told the tile height instead. TILE_ROW_LAYOUT is already that tall and needs none of it.
			SizeLayoutWidget rowSize = SizeLayoutWidget.Cast(row);
			if (rowSize)
				rowSize.SetHeightOverride(TILE_ROW_HEIGHT);

			// a chip row uses none of the number columns, and hides its name clip rather than the text
			// inside it - both clips are Fill, so an emptied clip would still claim half the row
			RK29_MenuRowKit.TrimRowColumns(row);

			Widget nameClip = row.FindAnyWidget("NameClip");
			if (nameClip)
			{
				nameClip.SetVisible(false);
			}
			else
			{
				TextWidget name = TextWidget.Cast(row.FindAnyWidget("RowName"));
				if (name)
					name.SetVisible(false);
			}

			StampSummaryChips(row, g);
		}

		int index = m_aTileGroup.Count();
		m_aTileGroup.Insert(g.m_sId);

		m_Menu.SetPlateToggled(row, "RowButton", "RowBg", m_Menu.Detail().OpenGroup() == g.m_sId);
		StampEntryMarks(row, g);

		m_Menu.AttachHandler(row, "RowButton", RK29_EMenuRowKind.TILE, index, m_aTileHandlers);
	}

	//------------------------------------------------------------------------------------------------
	//! Whether this group is issuing nothing at all right now. Two shapes of empty and one answer:
	//! an EXCLUSIVE group holding no pick - night vision nobody chose, a bag slot answered None -
	//! and a counted group every one of whose entries stands at zero.
	protected bool TileIsEmpty(notnull RK29_ResolvedGroup g)
	{
		if (g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
			return RK29_KitResolve.PickedEntry(g, m_Menu.Picks()) == null;

		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (e && RK29_KitResolve.PickedCount(g, e, m_Menu.Picks()) > 0)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! An empty group: its caption, unchanged and still carrying whatever padlock it has earned, and
	//! under it one line saying what is on offer. It still opens the same panel the tile would have
	//! and still lights while that panel is open - the only thing it gives up is the picture it had
	//! nothing to put in.
	protected void StampEmptyGroupRow(notnull RK29_ResolvedGroup g)
	{
		RK29_MenuRowKit.StampHeader(m_wColTiles, SmallTileCaptionOf(g),
			RK29_MenuRowKit.LockFlag(SmallTileLocked(g)));

		Widget row = RK29_MenuRowKit.StampSlimRow(m_wColTiles, AvailableNoteOf(g));
		if (!row)
			return;

		int index = m_aTileGroup.Count();
		m_aTileGroup.Insert(g.m_sId);

		m_Menu.SetPlateToggled(row, "RowButton", "RowBg", m_Menu.Detail().OpenGroup() == g.m_sId);
		m_Menu.AttachHandler(row, "RowButton", RK29_EMenuRowKind.TILE, index, m_aTileHandlers);
	}

	//------------------------------------------------------------------------------------------------
	//! What an empty group says on its right: how many answers are waiting behind it. A group with
	//! none at all - every entry closed at zero by an override - says so outright, because "0
	//! available" reads as a count that failed rather than as a group offering nothing.
	protected string AvailableNoteOf(notnull RK29_ResolvedGroup g)
	{
		int available = RK29_MenuRowKit.AvailableCount(g);
		if (available < 1)
			return "None";

		return available.ToString() + " available";
	}

	//------------------------------------------------------------------------------------------------
	//! One garment attachment in this column, for the groups m_bSignpostInLoadout names. Night vision
	//! is worth standing beside the kit's weapons and gear - a player who never opens the Appearance
	//! tab would otherwise never learn it exists - but it seats on the helmet and is edited under it,
	//! so this row navigates and never opens a panel of its own. In every one of its states, so that
	//! one row means one thing: the click always goes to the garment that governs it.
	//!
	//! What changes with the state is only how much room it takes. Worn is a full tile like any other
	//! piece of kit; empty or refused is the one line, because a picture of nothing is not worth 64
	//! pixels and the words are what there is to read.
	protected void StampGarmentLink(notnull RK29_ResolvedGroup g)
	{
		// no padlock on this caption in any state, the blocked one included: what a lock says is "there
		// is nothing you can do here", and the fix is one pick away on the other tab
		RK29_MenuRowKit.StampHeader(m_wColTiles, SmallTileCaptionOf(g));

		// Something worn is worth exactly the space anything else the kit carries gets: the full tile,
		// with its picture and its name under the marquee that scrolls it when it overruns. Shrinking
		// only happens where there is nothing to show - an unanswered seat or one the garment refuses
		// - and then the words are the whole content.
		//
		// ExclusiveAnswer and not PickedEntry: it is the read the apply makes, so the tile cannot
		// picture night vision the body will not be wearing. A pick naming a blocked entry survives in
		// the pick set on purpose, ready for the helmet that can take it again.
		RK29_ResolvedEntry worn;
		if (!RK29_MenuRowKit.BlockedByHost(g))
			worn = RK29_KitResolve.ExclusiveAnswer(g, m_Menu.Picks());

		Widget row;
		if (worn)
		{
			row = RK29_MenuRowKit.StampTile(m_wColTiles, m_Menu.EntryLabelIn(g, worn));
			if (row)
				RK29_MenuRowKit.FillPreview(row, m_Menu.EntryPreviewPrefab(worn, g));

			if (row)
				RK29_MenuRowKit.ShowEntryMarks(row, worn, m_Menu.HoverTip(), m_aTileTipHandlers);

			// no "+N more": no tile in this column carries one - the weapons do not - and it is the
			// worn tiles on the Appearance tab that do. A tile that reads like the ones beside it is
			// worth more here than a second hint that it opens
		}
		else
		{
			row = RK29_MenuRowKit.StampSlimRow(m_wColTiles, GarmentLinkNoteOf(g));
		}

		if (!row)
			return;

		int index = m_aTileGroup.Count();
		m_aTileGroup.Insert(g.m_sId);

		// no toggled plate: this row is never the open panel, whatever the detail band is showing
		m_Menu.AttachHandler(row, "RowButton", RK29_EMenuRowKind.GARMENT_LINK, index, m_aTileHandlers);
	}

	//------------------------------------------------------------------------------------------------
	//! What an empty garment attachment says on its right: how many it could be wearing, or - when
	//! the worn garment cannot seat it at all - what would fix that. Only the two empty states reach
	//! here; a seat holding something is a tile and names what it holds.
	protected string GarmentLinkNoteOf(notnull RK29_ResolvedGroup g)
	{
		if (RK29_MenuRowKit.BlockedByHost(g))
			return RK29_MenuRowKit.HostNeedOf(m_Menu.Offer(), g);

		return AvailableNoteOf(g);
	}

	//------------------------------------------------------------------------------------------------
	//! GroupFullyPinned's question asked of a weapon slot: is anything behind this tile changeable?
	//! Locked means the group offers fewer than two answers and every group the gun owns is
	//! uneditable - an EXCLUSIVE one (optic seat, bayonet, and the synthesized loaded-magazine
	//! selector, deliberately not skipped) below two answers, a counted one with every entry pinned.
	//! A group resolving to no weapon is locked outright: parade's M21 would open an empty panel.
	protected bool WeaponTileLocked(notnull RK29_ResolvedGroup g)
	{
		if (RK29_MenuRowKit.SelectableCount(g) > 1)
			return false;

		string weaponId = m_Menu.ResolvedWeaponIdOf(g);
		if (weaponId == "")
			return true;

		foreach (RK29_ResolvedGroup held : m_Menu.Offer())
		{
			if (held && held.m_sOwnerWeapon == weaponId && HeldGroupEditable(held))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether a group a weapon or gear set owns offers the player any change: an EXCLUSIVE one with
	//! two answers, a counted one with an unpinned item entry - the same rows the detail pane stamps
	//! and GroupFullyPinned reads.
	protected bool HeldGroupEditable(notnull RK29_ResolvedGroup held)
	{
		if (held.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
			return RK29_MenuRowKit.SelectableCount(held) > 1;

		foreach (RK29_ResolvedEntry e : held.m_aEntries)
		{
			if (e && RK29_EntryItem.Cast(e.m_Def) && !RK29_MenuRowKit.IsPinnedEntry(e))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The caption padlock of a non-weapon tile. A gear set's panel holds more than its own list - the
	//! variant and the groups it brings - so it reads the way WeaponTileLocked does, not GroupFullyPinned.
	protected bool SmallTileLocked(notnull RK29_ResolvedGroup g)
	{
		if (g.IsGearSetPick())
			return GearSetTileLocked(g);

		return RK29_MenuRowKit.GroupFullyPinned(g);
	}

	//------------------------------------------------------------------------------------------------
	//! Locked only when nothing behind the tile moves: one set to pick, and under it no variant
	//! choice and every row pinned. WeaponTileLocked's mirror, keyed by the picked set's id.
	protected bool GearSetTileLocked(notnull RK29_ResolvedGroup g)
	{
		if (RK29_MenuRowKit.SelectableCount(g) > 1)
			return false;

		RK29_ResolvedEntry chosen = RK29_KitResolve.PickedEntry(g, m_Menu.Picks());
		if (!chosen)
			return true;

		foreach (RK29_ResolvedGroup held : m_Menu.Offer())
		{
			if (held && held.m_sOwnerGearSet == chosen.m_sId && HeldGroupEditable(held))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! One "4x [render]" chip per item a counted group is issuing, in offer order; an entry the picks
	//! hold at zero is not shown. The chip's preview is layout-authored like every ItemPreviewWidget
	//! here: a procedural one carries none of the authored texture state and draws a black field.
	//! RowChipsClip is the marquee clip carrying the row's Fill width, so it is revealed too.
	protected void StampSummaryChips(notnull Widget row, notnull RK29_ResolvedGroup g)
	{
		Widget chipsClip = row.FindAnyWidget("RowChipsClip");
		if (chipsClip)
			chipsClip.SetVisible(true);

		Widget chips = row.FindAnyWidget("RowChips");
		if (!chips)
			return;

		chips.SetVisible(true);

		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e)
				continue;

			int count = RK29_KitResolve.PickedCount(g, e, m_Menu.Picks());
			if (count <= 0)
				continue;

			Widget chip = GetGame().GetWorkspace().CreateWidgets(SUMMARY_CHIP_LAYOUT, chips);
			if (!chip)
				continue;

			TextWidget chipCount = TextWidget.Cast(chip.FindAnyWidget("ChipCount"));
			if (chipCount)
				chipCount.SetText(count.ToString() + "x");

			RK29_MenuRowKit.StampChipPreview(chip, m_Menu.ItemEntryPrefab(e));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Whether the gun this weapon tile stands for is carrying magnified glass. Asked through
	//! RK29_KitResolve.IsMagnifiedEntry exactly as the optic rows are, so an exempt point reads
	//! unmagnified here too and the tile cannot say one thing while the list says another. Per
	//! weapon, because a kit can carry two scoped guns.
	protected bool WeaponWearsMagnified(notnull RK29_ResolvedGroup g)
	{
		RK29_KitSetup setup = RK29_MenuRowKit.Setup();
		if (!setup)
			return false;

		RK29_ResolvedEntry chosen = RK29_KitResolve.PickedEntry(g, m_Menu.Picks());
		if (!chosen)
			return false;

		RK29_EntryWeapon weaponEntry = RK29_EntryWeapon.Cast(chosen.m_Def);
		if (!weaponEntry)
			return false;

		foreach (RK29_ResolvedGroup point : m_Menu.Offer())
		{
			if (!point || !point.m_bIsOpticsPoint || point.m_sOwnerWeapon != weaponEntry.m_sWeapon)
				continue;

			// the apply's read: a pick naming a blocked glass seats the default, not that glass
			RK29_ResolvedEntry seated = RK29_KitResolve.ExclusiveAnswer(point, m_Menu.Picks());
			if (seated && RK29_KitResolve.IsMagnifiedEntry(setup, point, seated))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! "" for an index the middle column no longer has; same shape as DetailRow and ClassAt.
	protected string TileGroupAt(int index)
	{
		if (index < 0 || index >= m_aTileGroup.Count())
			return "";

		return m_aTileGroup[index];
	}

	//------------------------------------------------------------------------------------------------
	//! A class change swaps the whole pick set: a pick names a group of the old class's offer. The
	//! old set is parked rather than thrown away, so stepping through the classes and back costs
	//! nothing.
	void OnClassClicked(int index)
	{
		if (index == m_Menu.ClassIndex() || !m_Menu.ClassAt(index))
			return;

		m_Menu.SavePicks();

		m_Menu.SetClassIndex(index);
		m_Menu.LoadPicks();
		m_Menu.Detail().ClearFold();
		m_Menu.Detail().SetSelectedWeaponGroup("");

		// the class column moves too, which is the one thing a pick change never does
		m_Menu.RefreshAll(true);
	}

	//------------------------------------------------------------------------------------------------
	void OnTileClicked(int index)
	{
		string groupId = TileGroupAt(index);
		if (groupId == "")
			return;

		// a new panel always opens folded in both senses: both folds belonged to the panel that was
		// showing
		m_Menu.Detail().ClearInnerFold();

		// clicking a weapon moves the selection to it, which is what the panel speaks for
		RK29_ResolvedGroup g = RK29_KitResolve.FindGroup(m_Menu.Offer(), groupId);
		if (g && g.m_sOwnerWeapon == "" && g.IsWeaponGroup())
			m_Menu.Detail().SetSelectedWeaponGroup(groupId);

		if (m_Menu.Detail().OpenGroup() == groupId)
			m_Menu.Detail().SetOpenGroup("");
		else
			m_Menu.Detail().SetOpenGroup(groupId);

		BuildTiles();
		m_Menu.Detail().BuildDetail();
	}

	//------------------------------------------------------------------------------------------------
	//! A garment attachment's row: go to where it is actually edited - the Appearance tab, that
	//! garment's panel, this section already unfolded under it. Landing folded would cost two more
	//! clicks than the row it replaced and leave the player on a helmet list with nothing saying why
	//! they were sent there.
	//!
	//! Not routed through OnModeClicked: that clears the fold, which would close the panel this is
	//! opening, and rebuilds both columns on the way. The tab is flipped here and the one rebuild
	//! below stamps the lit tab itself - see UpdateModeTabs.
	void OnGarmentLinkClicked(int index)
	{
		string groupId = TileGroupAt(index);
		if (groupId == "")
			return;

		RK29_ResolvedGroup g = RK29_KitResolve.FindGroup(m_Menu.Offer(), groupId);
		if (!g || !g.IsGarmentAttachmentGroup())
			return;

		// the fold belongs to the tab being left, exactly as OnModeClicked reads it. What the tile
		// column is highlighting does not: leaving it alone is what brings the player back to the
		// weapon they had selected.
		m_bAppearance = true;
		m_Menu.Detail().ClearFold();

		// the garment's own group is the panel; this one is a section inside it. A slot dressed by block
		// clothing has no such group, and then the attachment is the panel.
		RK29_ResolvedGroup host = HostGroupOf(g.m_sGarmentSlot);
		if (host)
		{
			m_Menu.Detail().SetOpenGroup(host.m_sId);

			// unfolded only where there is something to choose. A seat the worn garment cannot take
			// states that on its folded tile and the garment above it is the row to change - unfolding
			// would land the player on greyed rows instead of on the tile that explains them.
			if (!RK29_MenuRowKit.BlockedByHost(g))
				m_Menu.Detail().SetOpenAttachmentGroup(g.m_sId);
		}
		else
		{
			m_Menu.Detail().SetOpenGroup(g.m_sId);
		}

		BuildTiles();
		m_Menu.Detail().BuildDetail();
	}

	//------------------------------------------------------------------------------------------------
	//! The clothing group dressing a loadout slot, or null where that slot is block clothing. The
	//! same walk BuildAppearanceTiles makes over the whole offer rather than the kit-level rest: a
	//! vest a gun brings with it owns its slot too.
	protected RK29_ResolvedGroup HostGroupOf(string slot)
	{
		if (slot == "")
			return null;

		foreach (RK29_ResolvedGroup candidate : m_Menu.Offer())
		{
			if (candidate && candidate.IsClothingGroup() && candidate.m_sWornSlot == slot)
				return candidate;
		}

		return null;
	}
}
