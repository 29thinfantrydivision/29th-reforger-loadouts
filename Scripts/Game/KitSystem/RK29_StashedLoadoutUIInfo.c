//------------------------------------------------------------------------------------------------
//! What a "Current Kit" deploy row is offering - identity, name and preview - resolved through
//! the kit manager rather than off the row's own resource, which is only the side's shared body.
//! Every method answers null/""/false for any other row. Client-side, and asked per player.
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

		// SCR_LoadoutButton.SetLoadout() does entityUIInfo.GetFaction().GetFactionColor() unguarded, so a
		// UIInfo whose side this world does not have takes the deploy menu down the moment a row is
		// built. Refusing to hand ours over falls back to the prefab icon.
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
	//! The kit behind a Current Kit row: the one the server last said this player is on, else the side's
	//! default.
	protected static RK29_Kit ResolveKit(SCR_BasePlayerLoadout loadout)
	{
		RK29_CurrentKitLoadout currentKit = RK29_CurrentKitLoadout.Cast(loadout);
		if (!currentKit)
			return null;

		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		PlayerController pc = GetGame().GetPlayerController();
		if (!mgr || !pc)
			return null;

		// what the server last applied wins, but only while it belongs to this row's side and is still
		// offered: the mirror is not cleared on a side change, and the server re-seeds at spawn on this
		// same test
		RK29_Kit stashed = mgr.Kits().Find(RK29_LocalStash.Kit());
		if (stashed && stashed.IsOffered() && stashed.m_sFactionKey == currentKit.GetFactionKey())
			return stashed;

		return mgr.Players().KitFor(pc.GetPlayerId(), currentKit.GetFactionKey());
	}

	//------------------------------------------------------------------------------------------------
	//! The kit a Current Kit mannequin should wear, resolved the way the server will. Null for every
	//! row that is not a Current Kit one.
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
	//! The kit's own short name ("Automatic Rifleman"), not the literal loadout name. Empty for
	//! every other row, which keeps its own name.
	static string ResolveName(SCR_BasePlayerLoadout loadout)
	{
		RK29_Kit kit = ResolveKit(loadout);
		if (!kit)
			return "";

		return kit.Label();
	}
}
