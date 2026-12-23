//------------------------------------------------------------------------------------------------
//! What a Current Kit deploy row offers this client's player: icon, name and preview, read from the kit
//! rather than from the row's shared body. Null or "" for any other row.
//------------------------------------------------------------------------------------------------
class RK29_StashedLoadoutUIInfo
{
	//------------------------------------------------------------------------------------------------
	static SCR_EditableEntityUIInfo Resolve(SCR_BasePlayerLoadout loadout)
	{
		RK29_Kit kit = ResolveKit(loadout);
		if (!kit || !kit.m_Standard.m_UIInfo)
			return null;

		SCR_EditableEntityUIInfo info = kit.Info();

		// SCR_LoadoutButton.SetLoadout() uses GetFaction() unchecked, so a side this world does not have
		// would crash the deploy menu. Null falls back to the prefab's icon.
		if (!info.GetFaction())
		{
			Print(string.Format("[RK29] kit '%1' is on side '%2', which this world does not have -"
				+ " falling back to the prefab icon", kit.m_sName, kit.m_sFactionKey),
				LogLevel.WARNING);
			return null;
		}

		return info;
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_Kit ResolveKit(SCR_BasePlayerLoadout loadout)
	{
		RK29_CurrentKitLoadout currentKit = RK29_CurrentKitLoadout.Cast(loadout);
		if (!currentKit)
			return null;

		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		PlayerController pc = GetGame().GetPlayerController();
		if (!mgr || !pc)
			return null;

		// the stash is not cleared on a side change, so it counts only for its own side; a spawn applies the
		// same rule
		RK29_Kit stashed = mgr.Kits().Find(RK29_LocalStash.Kit());
		if (stashed && stashed.IsOffered() && stashed.m_sFactionKey == currentKit.GetFactionKey())
			return stashed;

		return mgr.Players().KitFor(pc.GetPlayerId(), currentKit.GetFactionKey());
	}

	//------------------------------------------------------------------------------------------------
	static RK29_ResolvedKit ResolvePreviewLoadout(SCR_BasePlayerLoadout loadout)
	{
		RK29_Kit kit = ResolveKit(loadout);
		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (!kit || !mgr)
			return null;

		array<ref RK29_ChoicePick> picks = {};
		if (RK29_LocalStash.Kit() == kit.m_sName)
			RK29_ChoicePicks.ParsePicks(RK29_LocalStash.Picks(), picks);
		return kit.Resolve(mgr.Setup(), picks);
	}

	//------------------------------------------------------------------------------------------------
	static string ResolveName(SCR_BasePlayerLoadout loadout)
	{
		RK29_Kit kit = ResolveKit(loadout);
		if (!kit)
			return "";

		return kit.Label();
	}
}
