//------------------------------------------------------------------------------------------------
//! The column of tiles: the kit's guns and gear or, on the Appearance tab, what the soldier wears.
//------------------------------------------------------------------------------------------------
class RK29_MenuTileColumn : RK29_MenuPanel
{
	protected static const ResourceName SUMMARY_CHIP_LAYOUT = "{AB29C0FFEEB22410}UI/KitSystem/RK29_SummaryChip.layout";

	//! The height TileRow.layout authors. Row.layout is lower, and rows of two heights read as two lists.
	protected static const float TILE_ROW_HEIGHT = 64.0;

	//! Added to a gun's body slot to place its tile. What RK29_KitSetup.PlaceOf puts above the guns is below
	//! this number, everything else is 0 and up.
	protected static const int WEAPON_BAND = -50;

	//! For a gun that got no slot, so that it still comes before the gear.
	protected static const int WEAPON_BAND_SINK = 3;
	protected Widget m_wColTiles;

	//! Apart from the rows' handlers: the tabs are part of the menu's layout and outlive a rebuild.
	protected ref array<ref RK29_LoadoutRowHandler> m_aTabs = {};
	protected bool m_bAppearance;

	//------------------------------------------------------------------------------------------------
	void Init(notnull RK29_LoadoutMenu menu, Widget colTiles)
	{
		Bind(menu);
		m_wColTiles = colTiles;

		m_aTabs.Insert(Attach(m_Menu.Root(), "BtnModeLoadout", RK29_EMenuRowKind.TAB_LOADOUT));
		m_aTabs.Insert(Attach(m_Menu.Root(), "BtnModeAppearance", RK29_EMenuRowKind.TAB_APPEARANCE));
	}

	//------------------------------------------------------------------------------------------------
	void Release()
	{
		ForgetRows();
		m_aTabs.Clear();

		m_wColTiles = null;
	}

	//------------------------------------------------------------------------------------------------
	void BuildTiles()
	{
		if (!m_wColTiles)
			return;

		m_Menu.HoverTip().HideHoverTip();
		RK29_WidgetUtil.ClearChildren(m_wColTiles);
		ForgetRows();

		UpdateModeTabs();
		if (m_bAppearance)
		{
			BuildAppearanceTiles();
			return;
		}

		array<RK29_ResolvedGroup> tiles = {};
		foreach (RK29_ResolvedGroup g : m_Edit.Groups())
		{
			// edited in the panel of its gun or gear set
			if (!g || g.m_sOwnerWeapon != "" || g.m_sOwnerGearSet != "")
				continue;

			tiles.Insert(g);
		}

		map<string, int> slots = WeaponGroupSlots();
		SortTiles(tiles, slots);

		foreach (RK29_ResolvedGroup g : tiles)
		{
			if (g.IsWeaponGroup())
			{
				int slot = RK29_MenuRowKit.ClaimedSlotOf(g, slots);

				// the lock is on the caption, which names the slot: the tile names the gun
				RK29_MenuRowKit.StampHeader(m_wColTiles, RK29_MenuWords.SlotCaptionOf(slot),
					RK29_MenuRowKit.LockFlag(TileLocked(g)));
				StampWeaponTile(g, slot);
				continue;
			}

			// on the other tab
			if (g.IsClothingGroup() || g.IsFacePaintGroup())
				continue;

			// edited under its garment on the other tab, with at most a link to it here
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
	//! One row for each garment slot, from the kit as issued: most slots have no group, only what the kit wears.
	protected void BuildAppearanceTiles()
	{
		for (int i = 0, n = RK29_WornSlots.NAMES.Count(); i < n; i++)
		{
			string slot = RK29_WornSlots.NAMES[i];

			RK29_ResolvedGroup g = null;
			// every group, not only the kit's own: a gun can bring a vest
			foreach (RK29_ResolvedGroup candidate : m_Edit.Groups())
			{
				if (candidate && candidate.IsClothingGroup() && candidate.m_sWornSlot == slot)
				{
					g = candidate;
					break;
				}
			}

			StampWornTile(slot, RK29_WornSlots.CAPTIONS[i], g);

			if (slot == "Hat")
				StampFacePaintTile();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! On every kit, locked where no pattern is offered. No picture: a pattern is a material on the head, not a
	//! prefab.
	protected void StampFacePaintTile()
	{
		RK29_ResolvedGroup g = null;
		foreach (RK29_ResolvedGroup candidate : m_Edit.Groups())
		{
			if (candidate && candidate.IsFacePaintGroup())
			{
				g = candidate;
				break;
			}
		}
		bool locked = !g || g.IsFixed();

		RK29_MenuRowKit.StampHeader(m_wColTiles, "FACE PAINT", RK29_MenuRowKit.LockFlag(locked));

		string label = "None";
		if (g)
			label = m_Edit.AnswerText(g);

		Widget row = RK29_MenuRowKit.StampTile(m_wColTiles, label);
		if (!row)
			return;

		if (g)
			StampEntryMarks(row, g);

		if (locked)
			return;

		Light(row, IsOpen(g));
		RK29_MenuRowKit.ShowMoreHint(row, g.AnswerCount() - 1);

		Attach(row, "RowButton", RK29_EMenuRowKind.TILE, RK29_MenuRowRef.Of(g.m_sId));
	}

	//------------------------------------------------------------------------------------------------
	protected void StampWornTile(string slot, string caption, RK29_ResolvedGroup g)
	{
		// a kit with one helmet can still choose what sits on it
		bool hosts = RK29_MenuRowKit.SlotHostsAttachment(m_Edit.Groups(), slot);
		bool opens = hosts || (g && g.WornBarred());

		RK29_MenuRowKit.StampHeader(m_wColTiles, caption,
			RK29_MenuRowKit.LockFlag(!opens && (!g || g.IsFixed())));

		ResourceName garment;
		if (m_Edit.Resolved())
			m_Edit.Resolved().m_Kit.m_mClothing.Find(slot, garment);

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

		// off the mannequin, so that a helmet shows the night vision on it
		IEntity onBody = m_Menu.Mannequin().GarmentAt(slot);
		if (onBody)
			RK29_MenuRowKit.FillPreviewEntity(row, onBody);
		else
			RK29_MenuRowKit.FillPreview(row, garment);

		if (g)
			StampEntryMarks(row, g);

		// a slot with no garment group can still hold a part, and then the tile opens that
		RK29_ResolvedGroup opener = g;
		if (!opener)
			opener = RK29_MenuRowKit.HostedAttachmentOn(m_Edit.Groups(), slot);

		if (!opener)
			return;

		Light(row, IsOpen(opener));

		// garments only: what sits on them is a section of the panel, not another garment
		if (g)
		{
			int more = g.RowCount() - 1;
			if (more == 0)
				more = g.AnswerCount() - 1;

			RK29_MenuRowKit.ShowMoreHint(row, more);
		}

		// a locked slot does not open, like the slots with no group at all
		if (!opens && opener.IsFixed())
			return;

		Attach(row, "RowButton", RK29_EMenuRowKind.TILE, RK29_MenuRowRef.Of(opener.m_sId));
	}

	//------------------------------------------------------------------------------------------------
	//! The open panel belongs to the tab being left.
	protected void ShowAppearance(bool want)
	{
		if (want == m_bAppearance)
			return;

		m_bAppearance = want;
		m_Menu.Detail().ClearFold();

		BuildTiles();
		m_Menu.Detail().BuildDetail();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateModeTabs()
	{
		if (!m_Menu.Root())
			return;

		Light(m_Menu.Root(), !m_bAppearance, "BtnModeLoadout", "ModeLoadoutBg");
		Light(m_Menu.Root(), m_bAppearance, "BtnModeAppearance", "ModeAppearanceBg");
	}

	//------------------------------------------------------------------------------------------------
	//! A group answered None counts too, so that its tile keeps its caption and its place.
	protected map<string, int> WeaponGroupSlots()
	{
		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		if (!setup)
			return new map<string, int>();

		RK29_WeaponClaims claims = new RK29_WeaponClaims(m_Edit.Groups(), m_Edit.Picks(), setup);
		claims.AddBareGroups(m_Edit.Groups(), setup);
		return claims.m_mSlotOfGroup;
	}

	//------------------------------------------------------------------------------------------------
	//! Never write this back to m_iPlace: the detail panel's sections go by that.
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
	//! An insertion sort because it is stable: groups with the same place keep the offer's order.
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
	//! Pictures the gun on the mannequin, parts and all. One entity in several previews is fine, vanilla does
	//! the same (SCR_InventoryMenuUI:753, SCR_InventorySlotUI:358).
	protected void StampWeaponTile(notnull RK29_ResolvedGroup g, int slot)
	{
		Widget row = RK29_MenuRowKit.StampTile(m_wColTiles, RK29_MenuWords.GunNameOf(m_Edit.Answer(g)));
		if (!row)
			return;

		Light(row, m_Menu.Detail().SelectedWeaponGroup() == g.m_sId || IsOpen(g));

		IEntity onBody = m_Menu.Mannequin().WeaponAt(slot);
		if (onBody)
			RK29_MenuRowKit.FillPreviewEntity(row, onBody);
		else
			RK29_MenuRowKit.FillPreview(row, RK29_MenuWords.PictureOf(m_Edit.Answer(g)));

		if (WeaponWearsMagnified(g))
			RK29_MenuRowKit.ShowMagnifiedBadge(row, "RowMagIconRight");

		StampSpareMagCount(row, slot);
		StampEntryMarks(row, g);

		Attach(row, "RowButton", RK29_EMenuRowKind.TILE, RK29_MenuRowRef.Of(g.m_sId));
	}

	//------------------------------------------------------------------------------------------------
	//! The marks of what the group holds. A tile has room for one badge, so a counted group shows its first.
	protected void StampEntryMarks(notnull Widget row, notnull RK29_ResolvedGroup g)
	{
		if (g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
		{
			ShowEntryMarks(row, m_Edit.Answer(g));
			return;
		}

		bool donorOnly;
		RK29_EBadge badge = RK29_EBadge.NONE;
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e)
				continue;

			bool entryDonorOnly = e.IsDonorOnly();
			RK29_EBadge entryBadge = e.Badge();
			if (!entryDonorOnly && entryBadge == RK29_EBadge.NONE)
				continue;

			if (m_Edit.CountOf(g, e) <= 0)
				continue;

			if (entryDonorOnly)
				donorOnly = true;

			if (badge == RK29_EBadge.NONE)
				badge = entryBadge;
		}

		if (donorOnly)
			ShowDonorBar(row);

		ShowBadge(row, badge);
	}

	//------------------------------------------------------------------------------------------------
	//! Counted on the mannequin by the engine, as SCR_InventorySlotUI does. Only spares for this gun: not the
	//! loaded magazine, and not the 40mm of a launcher under it.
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

		// by muzzle: a rifle with a launcher is one weapon with two muzzles
		int spares = 0;
		BaseMuzzleComponent countMuzzle = weaponComp.GetCurrentMuzzle();
		if (countMuzzle)
			spares = manager.GetMagazineCountByMuzzle(body, countMuzzle);
		else
			spares = manager.GetMagazineCountByWeapon(weaponComp);

		if (spares <= 0)
			return;

		countText.SetText("+" + spares.ToString());
		StampMagGlyph(row, weaponComp);
		ammoBox.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	//! The picture SCR_InventorySlotUI uses. Where the muzzle has none, the layout's default stays.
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

		// m_sProgress cannot say that there is no fill: left out of the config it reads "magazine-default-fill",
		// which drew a magazine over the RPG's rocket
		if (!info.m_MagIndicator.m_bProgressBar || info.m_MagIndicator.m_sProgress == "")
		{
			fillImg.SetVisible(false);
			return;
		}

		fillImg.SetVisible(true);
		fillImg.LoadImageFromSet(0, imageset, info.m_MagIndicator.m_sProgress);
		// each magazine has its own mask: the AK's would cut a pistol's fill into a curve
		if (info.m_MagIndicator.m_sProgressAlphaMask != "")
			fillImg.LoadMaskFromSet(imageset, info.m_MagIndicator.m_sProgressAlphaMask);

		// always full: every magazine issued is fresh, where vanilla goes by the rounds left
		fillImg.SetMaskProgress(1.0);
	}

	//------------------------------------------------------------------------------------------------
	//! A caption over one row: the one item of an exclusive group, or a chip for each item of a counted one.
	protected void StampSmallTile(notnull RK29_ResolvedGroup g)
	{
		// one line instead of a tile, or groups nobody took from push the rest off the screen
		if (TileIsEmpty(g))
		{
			StampEmptyGroupRow(g);
			return;
		}

		// a locked group still opens: its rows name what the chips only picture
		RK29_MenuRowKit.StampHeader(m_wColTiles, RK29_MenuRowKit.Upper(g.Label()),
			RK29_MenuRowKit.LockFlag(TileLocked(g)));

		Widget row;
		if (g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
		{
			row = RK29_MenuRowKit.StampTile(m_wColTiles, m_Edit.AnswerText(g));
			if (!row)
				return;

			RK29_ResolvedEntry answer = m_Edit.Answer(g);
			RK29_MenuRowKit.FillPreview(row, RK29_MenuWords.PictureOf(answer));
			RK29_MenuRowKit.FillGearSetIcon(row, answer);
			if (g.IsSpecialtyGroup())
				RK29_MenuRowKit.FillSpecialty(row, answer);
		}
		else
		{
			row = GetGame().GetWorkspace().CreateWidgets(RK29_MenuRowKit.ROW_LAYOUT, m_wColTiles);
			if (!row)
				return;

			SizeLayoutWidget rowSize = SizeLayoutWidget.Cast(row);
			if (rowSize)
				rowSize.SetHeightOverride(TILE_ROW_HEIGHT);

			// only chips here. The name's clip is hidden, not its text: an emptied clip still fills half the row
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

		Light(row, IsOpen(g));
		StampEntryMarks(row, g);

		Attach(row, "RowButton", RK29_EMenuRowKind.TILE, RK29_MenuRowRef.Of(g.m_sId));
	}

	//------------------------------------------------------------------------------------------------
	protected bool TileIsEmpty(notnull RK29_ResolvedGroup g)
	{
		if (g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
			return m_Edit.Answer(g) == null;

		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (e && m_Edit.CountOf(g, e) > 0)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void StampEmptyGroupRow(notnull RK29_ResolvedGroup g)
	{
		RK29_MenuRowKit.StampHeader(m_wColTiles, RK29_MenuRowKit.Upper(g.Label()),
			RK29_MenuRowKit.LockFlag(TileLocked(g)));

		Widget row = RK29_MenuRowKit.StampSlimRow(m_wColTiles, AvailableNoteOf(g));
		if (!row)
			return;

		Light(row, IsOpen(g));
		Attach(row, "RowButton", RK29_EMenuRowKind.TILE, RK29_MenuRowRef.Of(g.m_sId));
	}

	//------------------------------------------------------------------------------------------------
	//! "None" and not "0 available", which reads as a count that failed.
	protected string AvailableNoteOf(notnull RK29_ResolvedGroup g)
	{
		int available = g.TakeableCount();
		if (available < 1)
			return "None";

		return available.ToString() + " available";
	}

	//------------------------------------------------------------------------------------------------
	//! A garment's part, shown here for those who never open the Appearance tab (m_bSignpostInLoadout). It is
	//! edited there, so a click always goes to its garment.
	protected void StampGarmentLink(notnull RK29_ResolvedGroup g)
	{
		// never a lock: where the worn garment refuses the part, another garment may take it
		RK29_MenuRowKit.StampHeader(m_wColTiles, RK29_MenuRowKit.Upper(g.Label()));

		// as issued: the pick can be a part the worn garment cannot take
		RK29_ResolvedEntry worn;
		if (!g.IsRefusedByHost())
			worn = m_Edit.Issued(g);

		Widget row;
		if (worn)
		{
			row = RK29_MenuRowKit.StampTile(m_wColTiles, worn.Label());
			if (row)
				RK29_MenuRowKit.FillPreview(row, worn.Picture());

			if (row)
				ShowEntryMarks(row, worn);

		}
		else
		{
			row = RK29_MenuRowKit.StampSlimRow(m_wColTiles, GarmentLinkNoteOf(g));
		}

		if (!row)
			return;

		// never lit: it opens no panel in this tab
		Attach(row, "RowButton", RK29_EMenuRowKind.GARMENT_LINK, RK29_MenuRowRef.Of(g.m_sId));
	}

	//------------------------------------------------------------------------------------------------
	protected string GarmentLinkNoteOf(notnull RK29_ResolvedGroup g)
	{
		if (g.IsRefusedByHost())
			return RK29_MenuWords.HostNeedOf(m_Edit.Groups(), g);

		return AvailableNoteOf(g);
	}

	//------------------------------------------------------------------------------------------------
	//! The padlock on a tile's caption: nothing behind the tile can be changed. A gun and a gear set open a
	//! panel of what they bring, so that has to be fixed as well. A slot answering with no gun is locked.
	protected bool TileLocked(notnull RK29_ResolvedGroup g)
	{
		bool isWeapon = g.IsWeaponGroup();
		if (!isWeapon && !g.IsGearSetPick())
			return g.IsFixed();

		if (g.AnswerCount() > 1)
			return false;

		string host;
		RK29_ResolvedEntry chosen = m_Edit.Answer(g);
		if (isWeapon)
			host = m_Edit.GunOf(g);
		else if (chosen)
			host = chosen.m_sId;
		if (host == "")
			return true;

		foreach (RK29_ResolvedGroup held : m_Edit.Groups())
		{
			if (!held)
				continue;

			string owner = held.m_sOwnerGearSet;
			if (isWeapon)
				owner = held.m_sOwnerWeapon;
			if (owner == host && held.IsEditable())
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! A chip for each item issued. Its preview has to come from a layout: one made in script draws black.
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

			int count = m_Edit.CountOf(g, e);
			if (count <= 0)
				continue;

			Widget chip = GetGame().GetWorkspace().CreateWidgets(SUMMARY_CHIP_LAYOUT, chips);
			if (!chip)
				continue;

			TextWidget chipCount = TextWidget.Cast(chip.FindAnyWidget("ChipCount"));
			if (chipCount)
				chipCount.SetText(count.ToString() + "x");

			RK29_MenuRowKit.StampChipPreview(chip, e.Picture());
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool WeaponWearsMagnified(notnull RK29_ResolvedGroup g)
	{
		RK29_ResolvedEntry chosen = m_Edit.Answer(g);
		if (!chosen)
			return false;

		RK29_EntryWeapon weaponEntry = RK29_EntryWeapon.Cast(chosen.m_Def);
		if (!weaponEntry)
			return false;

		foreach (RK29_ResolvedGroup point : m_Edit.Groups())
		{
			if (!point || !point.m_bIsOpticsPoint || point.m_sOwnerWeapon != weaponEntry.m_sWeapon)
				continue;

			// as issued: a blocked sight that was picked is not on the gun
			RK29_ResolvedEntry seated = m_Edit.Issued(point);
			if (seated && point.IsMagnified(seated))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnTileClicked(string groupId)
	{
		m_Menu.Detail().ClearInnerFold();

		RK29_ResolvedGroup g = m_Edit.Group(groupId);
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
	//! To the garment's panel on the Appearance tab, with this part's list unfolded. Not through ShowAppearance,
	//! which would rebuild both columns on the way.
	protected void OnGarmentLinkClicked(string groupId)
	{
		RK29_ResolvedGroup g = m_Edit.Group(groupId);
		if (!g || !g.IsGarmentAttachmentGroup())
			return;

		// the selected weapon stays, for when the player comes back
		m_bAppearance = true;
		m_Menu.Detail().ClearFold();

		// with no garment group in this slot the part is the panel itself
		RK29_ResolvedGroup host = HostGroupOf(g.m_sGarmentSlot);
		if (host)
		{
			m_Menu.Detail().SetOpenGroup(host.m_sId);

			// a refused part stays folded: its tile says why, and the garment to change is above it
			if (!g.IsRefusedByHost())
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
	//! Null where the slot is no choice of this kit.
	protected RK29_ResolvedGroup HostGroupOf(string slot)
	{
		if (slot == "")
			return null;

		foreach (RK29_ResolvedGroup candidate : m_Edit.Groups())
		{
			if (candidate && candidate.IsClothingGroup() && candidate.m_sWornSlot == slot)
				return candidate;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsOpen(notnull RK29_ResolvedGroup g)
	{
		return m_Menu.Detail().OpenGroup() == g.m_sId;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnRowClicked(RK29_EMenuRowKind kind, RK29_MenuRowRef stamped, int button)
	{
		if (kind == RK29_EMenuRowKind.TAB_LOADOUT)
			ShowAppearance(false);
		else if (kind == RK29_EMenuRowKind.TAB_APPEARANCE)
			ShowAppearance(true);
		else if (stamped && kind == RK29_EMenuRowKind.GARMENT_LINK)
			OnGarmentLinkClicked(stamped.m_sGroup);
		else if (stamped)
			OnTileClicked(stamped.m_sGroup);
	}
}
