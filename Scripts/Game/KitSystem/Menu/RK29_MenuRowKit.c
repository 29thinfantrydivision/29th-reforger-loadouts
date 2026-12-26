//------------------------------------------------------------------------------------------------
//! What a click on a row means.
enum RK29_EMenuRowKind
{
	KIT_ROW,
	TILE,
	DETAIL_ENTRY,
	COUNT_MINUS,
	COUNT_PLUS,

	//! The gun, garment or gear set of the open panel: opens its own list.
	HOST_FOLD,

	//! Makes this the magazine the gun starts with.
	LOADED_TOGGLE,
	ATTACHMENT_FOLD,
	PRESET_STANDARD,

	//! Left click loads it, right click opens its menu, a hold drags it.
	PRESET_ROW,
	PRESET_MENU_OVERWRITE,
	PRESET_MENU_DELETE,
	PRESET_MENU_QUICKBAR_SAVE,
	PRESET_MENU_QUICKBAR_CLEAR,
	TAB_LOADOUT,
	TAB_APPEARANCE,

	//! A garment's part in the tile column: goes to that garment.
	GARMENT_LINK,
	LOAD_ORDER_SWITCH,
	RUN_ADD,
	RUN_REMOVE,
	GUN_FILTER
}

//------------------------------------------------------------------------------------------------
//! What a caption carries after its words, hidden in the layout until asked for.
enum RK29_EHeaderFlags
{
	NONE = 0,

	//! What a budget stands at, see RK29_HeaderSupply.
	SUPPLY = 1,

	//! Nothing behind the caption can be changed.
	LOCK = 2
}

//------------------------------------------------------------------------------------------------
//! What is spent of a budget, and the bounds it has to stay between.
class RK29_HeaderSupply
{
	int m_iSpend;

	//! 0 = none, and nothing is drawn for it.
	int m_iMin;

	int m_iMax;
}

//------------------------------------------------------------------------------------------------
//! Makes rows and captions for all the menu's columns and puts the marks on them. Holds no state.
//------------------------------------------------------------------------------------------------
class RK29_MenuRowKit
{
	static const ResourceName ROW_LAYOUT = "{AB29C0FFEEB20035}UI/KitSystem/RK29_Row.layout";
	protected static const ResourceName TILE_ROW_LAYOUT = "{AB29C0FFEEB21600}UI/KitSystem/RK29_TileRow.layout";
	protected static const ResourceName HEADER_LAYOUT = "{AB29C0FFEEB21700}UI/KitSystem/RK29_Header.layout";

	protected static const ResourceName GUN_FILTER_BAR_LAYOUT = "{AB29C0FFEEE90400}UI/KitSystem/RK29_GunFilterBar.layout";
	protected static const ResourceName GUN_FILTER_BUTTON_LAYOUT = "{AB29C0FFEEE90401}UI/KitSystem/RK29_GunFilterButton.layout";
	protected static const float GUN_FILTER_GAP = 18;

	//! For a group that claimed no body slot. Above every real slot, so that it sorts last.
	protected static const int NO_SLOT = 9999;

	protected static const string VERSION_FOLD_SUFFIX = "#versions";

	//! The gray of a budget's bounds, and how strongly BoundAlpha draws them.
	protected static const int BOUND_INK_R = 189;
	protected static const int BOUND_INK_G = 189;
	protected static const int BOUND_INK_B = 188;
	protected static const int BOUND_ALPHA_ON = 255;
	protected static const int BOUND_ALPHA_NEAR = 209;
	protected static const int BOUND_ALPHA_FAR = 158;

	protected static const float SLIM_ROW_HEIGHT = 28.0;

	//! Name and description of a specialty, one above the other in the height of a row.
	protected static const float NAME_LEFT = 8;
	protected static const float NAME_LIFT = 24;

	static const float STEP_LIT = 1.0;

	//! On the LOADED mark of a row the gun does not start with.
	static const float LOADED_DIM = 0.5;

	//------------------------------------------------------------------------------------------------
	//! These columns keep their width while what is in them is hidden, which cuts long kit names off.
	static void TrimRowColumns(notnull Widget row)
	{
		Widget magCol = row.FindAnyWidget("RowMagCol");
		if (magCol)
			magCol.SetVisible(false);

		Widget valueCol = row.FindAnyWidget("RowValueCol");
		if (valueCol)
			valueCol.SetVisible(false);
	}

	//------------------------------------------------------------------------------------------------
	//! Null where the row could not be made: attach nothing then.
	static Widget StampTile(Widget parent, string label)
	{
		Widget row = GetGame().GetWorkspace().CreateWidgets(TILE_ROW_LAYOUT, parent);
		if (!row)
			return null;

		RK29_WidgetUtil.SetText(row, "RowName", label);
		return row;
	}

	//------------------------------------------------------------------------------------------------
	//! A specialty has no picture, so its words get that room.
	static void FillSpecialty(notnull Widget row, notnull RK29_ResolvedEntry e)
	{
		Widget picture = row.FindAnyWidget("RowPreviewSize");
		if (picture)
			picture.SetVisible(false);

		TextWidget note = TextWidget.Cast(row.FindAnyWidget("RowNote"));
		Widget name = row.FindAnyWidget("NameClip");
		if (!note || !name || e.Description() == "")
			return;

		note.SetText(e.Description());
		note.SetVisible(true);
		LayoutSlot.SetPadding(name, NAME_LEFT, 0, 0, NAME_LIFT);
	}

	//------------------------------------------------------------------------------------------------
	static Widget StampGunFilterBar(Widget parent)
	{
		Widget bar = GetGame().GetWorkspace().CreateWidgets(GUN_FILTER_BAR_LAYOUT, parent);
		if (!bar)
			return null;

		return bar.FindAnyWidget("FilterRow");
	}

	//------------------------------------------------------------------------------------------------
	static Widget StampGunFilterButton(notnull Widget bar, string label, bool gapBefore)
	{
		Widget button = GetGame().GetWorkspace().CreateWidgets(GUN_FILTER_BUTTON_LAYOUT, bar);
		if (!button)
			return null;

		if (gapBefore)
			LayoutSlot.SetPadding(button, GUN_FILTER_GAP, 0, 2, 0);

		RK29_WidgetUtil.SetText(button, "FilterLabel", label);
		return button;
	}

	//------------------------------------------------------------------------------------------------
	static int ClaimedSlotOf(RK29_ResolvedGroup g, notnull map<string, int> slots)
	{
		int slot;
		if (!g || !slots.Find(g.m_sId, slot) || slot < 0)
			return NO_SLOT;

		return slot;
	}

	//------------------------------------------------------------------------------------------------
	//! `supply` and its flag only work together. Answers the caption's button, for a hover tip: layout and text
	//! widgets and transparent images raise no mouse enter.
	static Widget StampHeader(Widget parent, string caption,
		RK29_EHeaderFlags flags = RK29_EHeaderFlags.NONE, RK29_HeaderSupply supply = null)
	{
		if (!parent)
			return null;

		Widget row = GetGame().GetWorkspace().CreateWidgets(HEADER_LAYOUT, parent);
		if (!row)
			return null;

		RK29_WidgetUtil.SetText(row, "HeaderText", caption);

		// showing the zone shows everything in it
		if ((flags & RK29_EHeaderFlags.SUPPLY) && supply)
		{
			Widget zone = row.FindAnyWidget("HeaderSupplyZone");
			if (zone)
				zone.SetVisible(true);

			StampSupplyNumbers(row, supply);
		}

		if (flags & RK29_EHeaderFlags.LOCK)
			RK29_WidgetUtil.RevealPair(row, "HeaderLockSize", "HeaderLockIcon", true);

		return row.FindAnyWidget("HeaderButton");
	}

	//------------------------------------------------------------------------------------------------
	static Widget StampActionHeader(Widget parent, string caption, string action)
	{
		if (!parent)
			return null;

		Widget row = GetGame().GetWorkspace().CreateWidgets(HEADER_LAYOUT, parent);
		if (!row)
			return null;

		RK29_WidgetUtil.SetText(row, "HeaderText", caption);
		RK29_WidgetUtil.SetText(row, "HeaderActionText", action);
		RK29_WidgetUtil.RevealPair(row, "HeaderActionSize", "HeaderAction", true);
		return row;
	}

	//------------------------------------------------------------------------------------------------
	//! A minimum not reached is red, because it is what refuses an Apply. Without one its number and line are
	//! hidden.
	protected static void StampSupplyNumbers(notnull Widget row, notnull RK29_HeaderSupply supply)
	{
		RK29_WidgetUtil.SetText(row, "HeaderTotal", supply.m_iSpend.ToString());
		RK29_WidgetUtil.SetText(row, "HeaderMax", supply.m_iMax.ToString());
		TintBound(row, "HeaderMax", BoundAlpha(supply.m_iSpend, supply.m_iMax, supply.m_iMax));

		bool hasFloor = supply.m_iMin > 0;
		Widget pipe = row.FindAnyWidget("HeaderPipeLeft");
		if (pipe)
			pipe.SetVisible(hasFloor);

		Widget minText = row.FindAnyWidget("HeaderMin");
		if (minText)
			minText.SetVisible(hasFloor);

		if (!hasFloor)
			return;

		RK29_WidgetUtil.SetText(row, "HeaderMin", supply.m_iMin.ToString());
		if (supply.m_iSpend < supply.m_iMin)
			TintWidget(row, "HeaderMin", UIColors.WARNING);
		else
			TintBound(row, "HeaderMin", BoundAlpha(supply.m_iSpend, supply.m_iMin, supply.m_iMax));
	}

	//------------------------------------------------------------------------------------------------
	//! The nearer the spend is to a bound, the stronger the bound is drawn. In three steps: a gradual change
	//! shimmers on every press.
	protected static int BoundAlpha(int spend, int bound, int budget)
	{
		int distance = Math.AbsInt(spend - bound);
		if (distance == 0)
			return BOUND_ALPHA_ON;

		if (distance <= Math.MaxInt(1, budget / 4))
			return BOUND_ALPHA_NEAR;

		return BOUND_ALPHA_FAR;
	}

	//------------------------------------------------------------------------------------------------
	protected static void TintBound(notnull Widget row, string widgetName, int alpha)
	{
		TintWidget(row, widgetName, Color.FromSRGBA(BOUND_INK_R, BOUND_INK_G, BOUND_INK_B, alpha));
	}

	//------------------------------------------------------------------------------------------------
	protected static void TintWidget(notnull Widget row, string widgetName, Color ink)
	{
		TextWidget text = TextWidget.Cast(row.FindAnyWidget(widgetName));
		if (text)
			text.SetColor(ink);
	}

	//------------------------------------------------------------------------------------------------
	static RK29_EHeaderFlags LockFlag(bool locked)
	{
		if (locked)
			return RK29_EHeaderFlags.LOCK;

		return RK29_EHeaderFlags.NONE;
	}

	//------------------------------------------------------------------------------------------------
	//! ToUpper changes the string in place and answers its length.
	static string Upper(string text)
	{
		string shouted = text;
		shouted.ToUpper();
		return shouted;
	}

	//------------------------------------------------------------------------------------------------
	static void StampChipPreview(notnull Widget chip, ResourceName prefab)
	{
		FillPreviewSlot(chip, "ChipPreviewSize", "ChipPreview", prefab);
	}

	//------------------------------------------------------------------------------------------------
	//! The wrapper holds the width of the column, so it is hidden where there is no picture.
	protected static void FillPreviewSlot(notnull Widget host, string boxName, string previewName,
		ResourceName prefab)
	{
		Widget box = host.FindAnyWidget(boxName);
		ItemPreviewWidget preview = ItemPreviewWidget.Cast(host.FindAnyWidget(previewName));
		if (!box || !preview)
			return;

		ItemPreviewManagerEntity previewMgr = RK29_MannequinView.GetItemPreviewManager();
		if (prefab == ResourceName.Empty || !previewMgr)
		{
			box.SetVisible(false);
			return;
		}

		previewMgr.SetPreviewItemFromPrefab(preview, prefab);
		preview.SetVisible(true);
		box.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	//! An empty prefab changes nothing: this preview has no wrapper to hide.
	static void FillPreview(notnull Widget row, ResourceName prefab)
	{
		if (prefab == ResourceName.Empty)
			return;

		ItemPreviewWidget rowPreview = ItemPreviewWidget.Cast(row.FindAnyWidget("RowPreview"));
		ItemPreviewManagerEntity previewMgr = RK29_MannequinView.GetItemPreviewManager();
		if (!rowPreview || !previewMgr)
			return;

		previewMgr.SetPreviewItemFromPrefab(rowPreview, prefab);
		rowPreview.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	//! For a gear set or variant with an icon and no icon prefab. Uses the None glyph, the one image in the
	//! tile's picture box.
	static void FillGearSetIcon(notnull Widget row, RK29_ResolvedEntry e)
	{
		if (!e)
			return;

		ResourceName imageset;
		string iconName;
		RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e.m_Def);
		RK29_GearSetVariant variant = RK29_GearSetVariant.Cast(e.m_Def);
		if (gearSet && gearSet.m_sIconPrefab == ResourceName.Empty)
		{
			imageset = gearSet.m_sIconImageset;
			iconName = gearSet.m_sIconName;
		}
		else if (variant)
		{
			imageset = variant.m_sIconImageset;
			iconName = variant.m_sIconName;
		}

		if (imageset == ResourceName.Empty || iconName == "")
			return;

		ImageWidget icon = ImageWidget.Cast(row.FindAnyWidget("RowNoneIcon"));
		if (!icon)
			return;

		icon.LoadImageFromSet(0, imageset, iconName);
		icon.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	//! The entity as it stands, parts and all.
	static void FillPreviewEntity(notnull Widget row, notnull IEntity entity)
	{
		ItemPreviewWidget rowPreview = ItemPreviewWidget.Cast(row.FindAnyWidget("RowPreview"));
		ItemPreviewManagerEntity previewMgr = RK29_MannequinView.GetItemPreviewManager();
		if (!rowPreview || !previewMgr)
			return;

		previewMgr.SetPreviewItem(rowPreview, entity);
		rowPreview.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	static void ShowMoreHint(notnull Widget row, int count)
	{
		if (count < 1)
			return;

		TextWidget hint = TextWidget.Cast(row.FindAnyWidget("RowMoreHint"));
		if (!hint)
			return;

		hint.SetText("+" + count.ToString() + " more");
		hint.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	static string VersionFoldId(string groupId)
	{
		return groupId + VERSION_FOLD_SUFFIX;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether anything sits on this slot's garment, parts it refuses included. The tile and the panel both ask
	//! this, so that no tile opens an empty panel.
	static bool SlotHostsAttachment(array<ref RK29_ResolvedGroup> offer, string garmentSlot)
	{
		return HostedAttachmentOn(offer, garmentSlot) != null;
	}

	//------------------------------------------------------------------------------------------------
	//! The first of them, or null. The tile opens it directly where the slot has no garment group.
	static RK29_ResolvedGroup HostedAttachmentOn(array<ref RK29_ResolvedGroup> offer, string garmentSlot)
	{
		if (!offer || garmentSlot == "")
			return null;

		foreach (RK29_ResolvedGroup g : offer)
		{
			if (!g || !g.IsGarmentAttachmentGroup() || g.m_sGarmentSlot != garmentSlot)
				continue;

			if (g.AnswerCount() > 1 || g.IsRefusedByHost())
				return g;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! A low row with a note at its right end. The empty name stays, as it is what pushes the note over.
	static Widget StampSlimRow(Widget parent, string note)
	{
		if (!parent)
			return null;

		Widget row = GetGame().GetWorkspace().CreateWidgets(ROW_LAYOUT, parent);
		if (!row)
			return null;

		SizeLayoutWidget rowSize = SizeLayoutWidget.Cast(row);
		if (rowSize)
			rowSize.SetHeightOverride(SLIM_ROW_HEIGHT);

		TrimRowColumns(row);

		if (note != "")
		{
			TextWidget noteText = TextWidget.Cast(row.FindAnyWidget("RowStateNote"));
			if (noteText)
			{
				noteText.SetText(note);
				noteText.SetVisible(true);
			}
		}

		return row;
	}

	//------------------------------------------------------------------------------------------------
	static void ShowMagnifiedBadge(notnull Widget row, string glyph)
	{
		Widget icon = row.FindAnyWidget(glyph);
		if (icon)
			icon.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	//! Shown for an exempt sight too: m_bMagnifiedExempt is about the rules, not about what the glass does.
	static void ShowZoomText(notnull Widget row, ResourceName optic)
	{
		TextWidget corner = TextWidget.Cast(row.FindAnyWidget("RowCornerValue"));
		if (!corner)
			return;

		corner.SetText(RK29_ZoomRange.TextOf(optic));
		corner.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	//! The layouts give every button a hover tint, a focus ring and sounds, which a grayed row would keep. Works
	//! for any row layout: a button it does not have is passed over.
	static void MuteRowButtons(notnull Widget row)
	{
		array<string> buttons = {"RowButton", "BtnMinus", "BtnPlus", "BtnLoaded"};
		foreach (string name : buttons)
		{
			Widget button = row.FindAnyWidget(name);
			if (!button)
				continue;
			SCR_ModularButtonComponent comp = SCR_ModularButtonComponent.FindComponent(button);
			if (comp)
				comp.IgnoreStandardInputs(true);
		}
		Widget loadedBox = row.FindAnyWidget("LoadedBox");
		if (loadedBox)
			loadedBox.SetVisible(false);
	}

	//------------------------------------------------------------------------------------------------
	//! Whether the button itself shows and hides its plate.
	static bool ButtonOwnsPlate(notnull SCR_ModularButtonComponent comp)
	{
		foreach (SCR_ButtonEffectBase effect : comp.GetAllEffects())
		{
			if (SCR_ButtonEffectVisibility.Cast(effect))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! An empty prefab hides the column.
	static void StampItemPreview(notnull Widget row, ResourceName prefab)
	{
		FillPreviewSlot(row, "RowItemPreviewSize", "RowItemPreview", prefab);
	}
}
