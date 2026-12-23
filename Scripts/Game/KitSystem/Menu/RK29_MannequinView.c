//------------------------------------------------------------------------------------------------
//! The loadout menu's soldier: his body, the camera on him, and the drag and wheel that move it. The body is
//! replaced on every dress (see RK29_MannequinDress.ApplyLoaded), so no caller may hold on to it.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
class RK29_MannequinView
{
	//! The limits of SCR_InventoryCharacterWidgetHelper.Update. The drag never pitches, so [0] is unused.
	protected static const vector MANNEQUIN_ROT_MIN = "-30 -180 0";
	protected static const vector MANNEQUIN_ROT_MAX = "0 180 0";
	//! The yaw of MANNEQUIN_ROT_MAX. Keep the two equal.
	protected static const float MANNEQUIN_YAW_LIMIT = 180.0;

	//! From SCR_InventoryCharacterWidgetHelper.Update. The zoom is negative so that a wheel forward moves in.
	protected static const float MANNEQUIN_SMOOTHING = 0.15;
	protected static const float MANNEQUIN_ROT_SPEED = 500.0;
	protected static const float MANNEQUIN_ZOOM_SPEED = -64.0;

	//! Cursor pixels to pending rotation; one pixel turns him half a degree. Raw pixels would sit at
	//! MANNEQUIN_PAN_CLAMP, and every drag would turn at the same speed.
	protected static const float MANNEQUIN_PAN_PER_PIXEL = 0.0625;

	//! Pending zoom for one wheel notch, about four degrees of FOV. Do not copy vanilla's 0.01 per unit: its
	//! inputResetEpsilon zeroes that before it is spent, so the inventory's mouse wheel does not zoom at all.
	protected static const float MANNEQUIN_ZOOM_PER_NOTCH = 4.0;

	//! Vanilla's limit on pending rotation, 160 pixels here. Only a cursor that teleports (alt-tab) gets
	//! there.
	protected static const float MANNEQUIN_PAN_CLAMP = 10.0;

	//! Compared with the square of the pending input; below it the input counts as spent.
	protected static const float MANNEQUIN_INPUT_EPSILON = 0.0001;

	//! No starting FOV is set: the body prefab's preview attributes frame him.
	protected static const float MANNEQUIN_FOV_MIN = 22.0;
	protected static const float MANNEQUIN_FOV_MAX = 60.0;

	protected static const int MANNEQUIN_TICK_MS = 16;
	protected static const float MANNEQUIN_TICK_SECONDS = MANNEQUIN_TICK_MS / 1000.0;

	//! From the layout: an ItemPreviewWidget made in script does not render.
	protected Widget m_wMannequinBox;
	protected ItemPreviewWidget m_wMannequinPreview;

	//! Shares its place with the mannequin; only one of the two is shown.
	protected Widget m_wDetailScroll;

	//! The SCR_CharacterInventoryPreviewAttributes of the body's storage. Not a ref: it belongs to the
	//! prefab. Null for a body without them, which then renders through the prefab's own camera and does not
	//! turn.
	protected PreviewRenderAttributes m_MannequinCamera;
	protected ref RK29_MannequinCameraHandler m_MannequinCameraHandler;

	//! m_iMannequinCursorX is in screen pixels, as of the last tick.
	protected bool m_bMannequinDragging;
	protected int m_iMannequinCursorX;

	//! Input the pump has not spent yet.
	protected float m_fMannequinYawInput;
	protected float m_fMannequinZoomInput;

	//! Degrees he has been turned, kept across dresses. Counted here because PreviewRenderAttributes has no
	//! way to read its rotation back. Only Teardown resets it.
	protected float m_fMannequinYaw;

	protected bool m_bMannequinPumpRunning;

	//! Local only. ClearMannequin has to delete it.
	protected IEntity m_MannequinBody;

	protected ref array<ResourceName> m_aDropped = {};

	//------------------------------------------------------------------------------------------------
	//! Spawns no body: that waits for the first dress.
	void Init(Widget root)
	{
		if (!root)
			return;

		m_wMannequinBox = RK29_WidgetUtil.Require(root, "MannequinBox");
		m_wMannequinPreview = ItemPreviewWidget.Cast(
			RK29_WidgetUtil.Require(root, "MannequinPreview"));
		m_wDetailScroll = RK29_WidgetUtil.Require(root, "DetailScroll");

		// on the workspace, as SCR_InventoryCharacterWidgetHelper does; ReleaseExternalHooks removes it
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (workspace && m_wMannequinBox)
		{
			m_MannequinCameraHandler = new RK29_MannequinCameraHandler();
			m_MannequinCameraHandler.m_View = this;
			workspace.AddHandler(m_MannequinCameraHandler);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The pump and the workspace handler outlive the dialog's widgets, so both have to be removed by hand.
	protected void ReleaseExternalHooks()
	{
		StopMannequinPump();
		m_bMannequinDragging = false;

		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (workspace && m_MannequinCameraHandler)
			workspace.RemoveHandler(m_MannequinCameraHandler);

		m_MannequinCameraHandler = null;
	}

	//------------------------------------------------------------------------------------------------
	//! For a world that is gone: the body and the widgets died with it, so the pointers are only dropped.
	void AbandonWithWorld()
	{
		ReleaseExternalHooks();

		m_MannequinCamera = null;
		m_MannequinBody = null;
		m_wMannequinPreview = null;
		m_wMannequinBox = null;
		m_wDetailScroll = null;
	}

	//------------------------------------------------------------------------------------------------
	//! For a dialog that closes.
	void Teardown()
	{
		ReleaseExternalHooks();

		// before ClearMannequin, which would call into it: vanilla destroys the widgets before it invokes
		// m_OnClose (SCR_ConfigurableDialogUi.Internal_Close)
		m_wMannequinPreview = null;

		ClearMannequin();

		m_fMannequinYaw = 0;

		m_wMannequinBox = null;
		m_wDetailScroll = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Spawns a new body and puts the whole kit on it. False leaves no body at all.
	bool DressLoaded(ResourceName bodyPrefab, notnull RK29_ResolvedKit resolved, string subject)
	{
		if (!SpawnMannequinBody(bodyPrefab))
		{
			ClearMannequin();
			return false;
		}

		array<ResourceName> dropped;
		RK29_MannequinDress.ApplyLoaded(m_MannequinBody, resolved, subject, dropped);
		m_aDropped.Clear();
		if (dropped)
			m_aDropped.InsertAll(dropped);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	array<ResourceName> Dropped()
	{
		return m_aDropped;
	}

	//------------------------------------------------------------------------------------------------
	//! Null before the first dress and after one that failed.
	IEntity Body()
	{
		if (!HasBody())
			return null;

		return m_MannequinBody;
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasBody()
	{
		return m_MannequinBody && !m_MannequinBody.IsDeleted();
	}

	//------------------------------------------------------------------------------------------------
	//! Null without a body, for a slot outside its weapon storage, and for an empty slot.
	IEntity WeaponAt(int slot)
	{
		if (!HasBody())
			return null;

		return RK29_MannequinDress.WeaponAt(m_MannequinBody, slot);
	}

	//------------------------------------------------------------------------------------------------
	IEntity GarmentAt(string slotName)
	{
		if (!HasBody())
			return null;

		return RK29_MannequinDress.GarmentAt(m_MannequinBody, slotName);
	}

	//------------------------------------------------------------------------------------------------
	void ShowMannequin(bool show)
	{
		if (m_wMannequinBox)
			m_wMannequinBox.SetVisible(show);

		if (m_wDetailScroll)
			m_wDetailScroll.SetVisible(!show);

		// a hidden widget raises no mouse-up, so the drag has to be ended here
		if (!show)
		{
			m_bMannequinDragging = false;
			StopMannequinPump();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Physical pixels, as mouse coordinates and GetScreenPos both are. The visibility test is needed because
	//! the detail list takes the same place, and a wheel over it must not zoom.
	bool CursorOverMannequin(int x, int y)
	{
		if (!m_wMannequinBox || !m_wMannequinBox.IsVisibleInHierarchy())
			return false;

		float posX, posY, sizeX, sizeY;
		m_wMannequinBox.GetScreenPos(posX, posY);
		m_wMannequinBox.GetScreenSize(sizeX, sizeY);

		return x >= posX && x <= posX + sizeX && y >= posY && y <= posY + sizeY;
	}

	//------------------------------------------------------------------------------------------------
	//! Reads the camera off the body. The attributes belong to the prefab, and the player's inventory screen
	//! reads the same instance, so they are reset here and again in ResetMannequinCamera.
	protected void FetchMannequinCamera(notnull IEntity body)
	{
		m_MannequinCamera = null;

		SCR_CharacterInventoryStorageComponent storage = SCR_CharacterInventoryStorageComponent.Cast(
			body.FindComponent(SCR_CharacterInventoryStorageComponent));
		if (!storage)
		{
			Print("[RK29] loadout menu: mannequin body has no character"
				+ " inventory storage - it renders through the prefab's own camera and cannot be"
				+ " turned", LogLevel.WARNING);
			return;
		}

		ItemAttributeCollection collection = storage.GetAttributes();
		if (!collection)
		{
			Print("[RK29] loadout menu: mannequin body's storage carries no"
				+ " attribute collection - it renders through the prefab's own camera and cannot"
				+ " be turned", LogLevel.WARNING);
			return;
		}

		m_MannequinCamera = PreviewRenderAttributes.Cast(
			collection.FindAttribute(SCR_CharacterInventoryPreviewAttributes));

		if (!m_MannequinCamera)
		{
			Print("[RK29] loadout menu: mannequin body authors no"
				+ " SCR_CharacterInventoryPreviewAttributes - it renders through the prefab's own"
				+ " camera and cannot be turned", LogLevel.WARNING);
			return;
		}

		m_MannequinCamera.ResetDeltaRotation();
		ApplyMannequinYaw();
	}

	//------------------------------------------------------------------------------------------------
	//! Call only right after a reset. From zero it does not matter whether RotateItemCamera limits the step
	//! or the total, which vanilla never makes clear.
	protected void ApplyMannequinYaw()
	{
		if (!m_MannequinCamera || m_fMannequinYaw == 0)
			return;

		vector replay = vector.Zero;
		replay[1] = m_fMannequinYaw;

		m_MannequinCamera.RotateItemCamera(replay, MANNEQUIN_ROT_MIN, MANNEQUIN_ROT_MAX);
	}

	//------------------------------------------------------------------------------------------------
	//! Leaves the prefab's shared attributes upright for the inventory screen. There is no reset for the FOV,
	//! so a zoom made here stays in the player's inventory.
	protected void ResetMannequinCamera()
	{
		if (!m_MannequinCamera)
			return;

		m_MannequinCamera.ResetDeltaRotation();
		m_MannequinCamera = null;
	}

	//------------------------------------------------------------------------------------------------
	//! A null camera means the prefab's own. forceRefresh only for a new body: forcing it on a drag throws
	//! the cached preview away every tick.
	protected void PresentMannequin(bool forceRefresh)
	{
		if (!m_wMannequinPreview || !HasBody())
			return;

		ItemPreviewManagerEntity previewMgr = GetItemPreviewManager();
		if (!previewMgr)
			return;

		previewMgr.SetPreviewItem(m_wMannequinPreview, m_MannequinBody, m_MannequinCamera,
			forceRefresh);
	}

	//------------------------------------------------------------------------------------------------
	void BeginMannequinDrag()
	{
		if (!m_MannequinCamera)
			return;

		int unusedY;
		WidgetManager.GetMousePos(m_iMannequinCursorX, unusedY);
		m_bMannequinDragging = true;
		StartMannequinPump();
	}

	//------------------------------------------------------------------------------------------------
	//! The pump goes on until the pending rotation is spent, so a flicked drag coasts to a stop.
	void EndMannequinDrag()
	{
		m_bMannequinDragging = false;
	}

	//------------------------------------------------------------------------------------------------
	//! Only the sign of `wheel` is used: the engine does not say what one notch amounts to.
	void ZoomMannequin(int wheel)
	{
		if (wheel == 0 || !m_MannequinCamera)
			return;

		float notch = MANNEQUIN_ZOOM_PER_NOTCH;
		if (wheel < 0)
			notch = -notch;

		m_fMannequinZoomInput += notch;
		StartMannequinPump();
	}

	//------------------------------------------------------------------------------------------------
	//! CallLater would queue another timer for every notch and press.
	protected void StartMannequinPump()
	{
		if (m_bMannequinPumpRunning)
			return;

		ScriptCallQueue queue = GetGame().GetCallqueue();
		if (!queue)
			return;

		m_bMannequinPumpRunning = true;
		queue.CallLater(MannequinCameraFrame, MANNEQUIN_TICK_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Has to run before this object goes: a repeating call on a dead object crashes.
	protected void StopMannequinPump()
	{
		if (!m_bMannequinPumpRunning)
			return;

		m_bMannequinPumpRunning = false;
		m_fMannequinYawInput = 0;
		m_fMannequinZoomInput = 0;

		ScriptCallQueue queue = GetGame().GetCallqueue();
		if (queue)
			queue.Remove(MannequinCameraFrame);
	}

	//------------------------------------------------------------------------------------------------
	//! One tick, after SCR_InventoryCharacterWidgetHelper.Update. The input is the cursor and the wheel
	//! event, because vanilla's Inventory_InspectPanX and Inventory_InspectZoom need InventoryMenuContext,
	//! which this dialog does not activate; they would read zero.
	protected void MannequinCameraFrame()
	{
		PreviewRenderAttributes camera = m_MannequinCamera;
		if (!camera || !m_wMannequinPreview)
		{
			StopMannequinPump();
			return;
		}

		if (m_bMannequinDragging)
		{
			int cursorX, unusedY;
			WidgetManager.GetMousePos(cursorX, unusedY);

			m_fMannequinYawInput = Math.Clamp(
				m_fMannequinYawInput + (cursorX - m_iMannequinCursorX) * MANNEQUIN_PAN_PER_PIXEL,
				-MANNEQUIN_PAN_CLAMP, MANNEQUIN_PAN_CLAMP);

			m_iMannequinCursorX = cursorX;
		}

		// otherwise the halving remainder would keep the pump running forever
		if (m_fMannequinYawInput * m_fMannequinYawInput < MANNEQUIN_INPUT_EPSILON)
			m_fMannequinYawInput = 0;
		if (m_fMannequinZoomInput * m_fMannequinZoomInput < MANNEQUIN_INPUT_EPSILON)
			m_fMannequinZoomInput = 0;

		float spentYaw = m_fMannequinYawInput * MANNEQUIN_SMOOTHING;
		float zoom = m_fMannequinZoomInput * MANNEQUIN_SMOOTHING;

		m_fMannequinYawInput = m_fMannequinYawInput - spentYaw;
		m_fMannequinZoomInput -= zoom;

		spentYaw = spentYaw * MANNEQUIN_TICK_SECONDS * MANNEQUIN_ROT_SPEED;
		zoom = zoom * MANNEQUIN_TICK_SECONDS * MANNEQUIN_ZOOM_SPEED;

		bool moved = false;

		if (spentYaw != 0)
		{
			vector spent = vector.Zero;
			spent[1] = spentYaw;
			camera.RotateItemCamera(spent, MANNEQUIN_ROT_MIN, MANNEQUIN_ROT_MAX);

			m_fMannequinYaw = Math.Clamp(m_fMannequinYaw + spentYaw, -MANNEQUIN_YAW_LIMIT,
				MANNEQUIN_YAW_LIMIT);

			moved = true;
		}

		if (zoom != 0)
		{
			camera.ZoomCamera(zoom, MANNEQUIN_FOV_MIN, MANNEQUIN_FOV_MAX);
			moved = true;
		}

		if (moved)
		{
			PresentMannequin(false);
			return;
		}

		if (!m_bMannequinDragging)
			StopMannequinPump();
	}

	//------------------------------------------------------------------------------------------------
	//! Shows the body the last dress made; without one the box is hidden.
	void RevealMannequin()
	{
		if (!m_wMannequinPreview || !HasBody() || !GetItemPreviewManager())
		{
			ShowMannequin(false);
			return;
		}

		ShowMannequin(true);

		// forced, because the widget samples the body when it is given one, and every dress makes a new body
		PresentMannequin(true);
		m_wMannequinPreview.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	//! Always a new body. Do not cache it: see RK29_MannequinDress.ApplyLoaded. A respawn costs no more than
	//! dressing the old body again did.
	protected bool SpawnMannequinBody(ResourceName prefab)
	{
		if (prefab == ResourceName.Empty)
		{
			Print("[RK29] loadout menu: mannequin skipped - no body prefab for"
				+ " this kit (set m_sBodyPrefab on its side config)", LogLevel.WARNING);
			return false;
		}

		ClearMannequin();

		Resource res = Resource.Load(prefab);
		if (!res.IsValid())
		{
			Print(string.Format("[RK29] loadout menu: mannequin body prefab did not load - %1",
				prefab), LogLevel.WARNING);
			return false;
		}

		BaseWorld world = RK29_MannequinDress.PreviewWorld(GetItemPreviewManager(), prefab);
		if (world)
			m_MannequinBody = GetGame().SpawnEntityPrefabLocal(res, world);
		if (!m_MannequinBody)
		{
			Print(string.Format("[RK29] loadout menu: mannequin body spawn failed for %1",
				prefab), LogLevel.WARNING);
			return false;
		}

		FetchMannequinCamera(m_MannequinBody);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Runs on every dress, so it must not reset m_fMannequinYaw. Safe with no body.
	void ClearMannequin()
	{
		m_aDropped.Clear();
		ResetMannequinCamera();

		if (m_MannequinBody)
		{
			ReleaseMannequinPreview();
			if (!m_MannequinBody.IsDeleted())
				SCR_EntityHelper.DeleteEntityAndChildren(m_MannequinBody);
			m_MannequinBody = null;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Before the delete, or the preview goes on sampling a deleted entity. Teardown has dropped the widget
	//! by then.
	protected void ReleaseMannequinPreview()
	{
		if (!m_wMannequinPreview)
			return;

		ItemPreviewManagerEntity previewMgr = GetItemPreviewManager();
		if (previewMgr)
			previewMgr.SetPreviewItem(m_wMannequinPreview, null);
	}

	//------------------------------------------------------------------------------------------------
	//! Spawned when the world has none. RK29_MenuRowKit uses it too.
	static ItemPreviewManagerEntity GetItemPreviewManager()
	{
		ChimeraWorld world = GetGame().GetWorld();
		if (!world)
			return null;

		ItemPreviewManagerEntity manager = world.GetItemPreviewManager();
		if (!manager)
		{
			Resource rsc = Resource.Load("{9F18C476AB860F3B}Prefabs/World/Game/ItemPreviewManager.et");
			if (rsc.IsValid())
				GetGame().SpawnEntityPrefabLocal(rsc, world);
			manager = world.GetItemPreviewManager();
		}
		return manager;
	}
}
