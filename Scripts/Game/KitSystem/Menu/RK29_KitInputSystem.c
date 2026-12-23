//------------------------------------------------------------------------------------------------
//! Registers the kit menu keybind. Client only, set up in ChimeraSystemsConfig.conf.
//------------------------------------------------------------------------------------------------
class RK29_KitInputSystem extends WorldSystem
{
	//------------------------------------------------------------------------------------------------
	override static void InitInfo(WorldSystemInfo outInfo)
	{
		super.InitInfo(outInfo);
		outInfo
			.SetAbstract(false)
			.SetUnique(true)
			.SetLocation(WorldSystemLocation.Client);
	}

	//------------------------------------------------------------------------------------------------
	override void OnInit()
	{
		// before any listener fires
		RK29_KeybindPrefs.RestoreOnce();
		RK29_LoadoutMenu.RegisterListeners();
	}
}
