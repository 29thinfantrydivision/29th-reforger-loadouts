//------------------------------------------------------------------------------------------------
//! The mod's entries in vanilla's notification feed. Text, icon and color are in
//! Configs/Notifications/Notifications.conf, which has the GUID of vanilla's config; its list merges with
//! vanilla's.
//------------------------------------------------------------------------------------------------
modded enum ENotification
{
	//! param1 = player id. Sent to everyone.
	RK29_LIVE_REKIT,

	//! param1 = RK29_EHandsBusy. Local.
	RK29_KIT_WAITING_HANDS,

	//! Local, whichever side cancelled.
	RK29_KIT_NOT_APPLIED,

	RK29_QUICKBAR_NOT_RESTORED,
}

//------------------------------------------------------------------------------------------------
//! %1 is " - <reason>", dash included, so a reason with no short wording leaves the line complete.
[BaseContainerProps(), SCR_BaseContainerCustomTitleEnum(ENotification, "m_NotificationKey")]
class RK29_NotificationHandsBusy : SCR_NotificationDisplayData
{
	//------------------------------------------------------------------------------------------------
	override string GetText(SCR_NotificationData data)
	{
		int reason;
		data.GetParams(reason);
		string text = ReasonText(reason);
		if (text != "")
			text = " - " + text;
		data.SetNotificationTextEntries(text);
		return super.GetText(data);
	}

	//------------------------------------------------------------------------------------------------
	protected static string ReasonText(RK29_EHandsBusy reason)
	{
		switch (reason)
		{
			case RK29_EHandsBusy.RELOADING:     return "reloading";
			case RK29_EHandsBusy.CHANGING_ITEM: return "switching items";
			case RK29_EHandsBusy.USING_ITEM:    return "using an item";
			case RK29_EHandsBusy.GESTURE:       return "finishing an action";
			case RK29_EHandsBusy.VEHICLE_DOOR:  return "getting in or out of a vehicle";
		}
		return "";
	}
}
