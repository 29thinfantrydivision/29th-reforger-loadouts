//------------------------------------------------------------------------------------------------
//! The kit and picks the server last told this client it has (RK29_RpcDo_KitSaved). Choices live on the
//! server, so RK29_PlayerKits.KitFor on a client only knows the side's default. Used by the deploy row and by
//! what the F4 menu opens with; both check it first.
//------------------------------------------------------------------------------------------------
class RK29_LocalStash
{
	protected static string s_sKit;

	//! As RK29_ChoicePicks.EncodePicks writes them.
	protected static string s_sPicks;

	//------------------------------------------------------------------------------------------------
	static void Mark(string kitName, string picksWire)
	{
		s_sKit = kitName;
		s_sPicks = picksWire;

		// next frame: this runs inside an RPC handler
		GetGame().GetCallqueue().CallLater(RefreshDeployRow, 0, false);
	}

	//------------------------------------------------------------------------------------------------
	static string Kit()
	{
		return s_sKit;
	}

	//------------------------------------------------------------------------------------------------
	static string Picks()
	{
		return s_sPicks;
	}

	//------------------------------------------------------------------------------------------------
	//! Statics outlive the world, so a restart in the same process would open on the last session's kit.
	static void Clear()
	{
		s_sKit = "";
		s_sPicks = "";

		// a call still armed by Mark would redraw the new session's row
		ScriptCallQueue queue = GetGame().GetCallqueue();
		if (queue)
			queue.Remove(RefreshDeployRow);
	}

	//------------------------------------------------------------------------------------------------
	protected static void RefreshDeployRow()
	{
		MenuManager mm = GetGame().GetMenuManager();
		if (!mm)
			return;

		MenuBase menu = mm.FindMenuByPreset(ChimeraMenuPreset.RespawnSuperMenu);
		if (!menu)
			return;

		Widget root = menu.GetRootWidget();
		if (!root)
			return;

		Widget holder = root.FindAnyWidget("LoadoutSelector");
		if (!holder)
			return;

		SCR_LoadoutRequestUIComponent comp = SCR_LoadoutRequestUIComponent.Cast(
			holder.FindHandler(SCR_LoadoutRequestUIComponent));
		if (!comp)
			return;

		// first, because the refresh below writes on a row this builds
		comp.RK29_RefreshLoadoutList();

		// vanilla uses the loadout manager unchecked
		if (GetGame().GetLoadoutManager())
			comp.RefreshLoadoutPreview();
	}
}
