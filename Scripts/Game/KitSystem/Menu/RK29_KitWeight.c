//------------------------------------------------------------------------------------------------
//! What a kit weighs, read off a dressed body by the vanilla call the inventory screen uses. Do not add it up
//! here instead: the two numbers would disagree, and encumbrance follows vanilla's.
//------------------------------------------------------------------------------------------------
class RK29_KitWeight
{
	//! There is no body to weigh. Callers test for a negative and show nothing.
	static const float NO_WEIGHT = -1;

	//------------------------------------------------------------------------------------------------
	//! Kilograms. `body` must already wear the current picks. Do not sum GetStorages(), which counts double.
	static float LiveTotal(IEntity body)
	{
		if (!body)
			return NO_WEIGHT;

		SCR_InventoryStorageManagerComponent manager = SCR_InventoryStorageManagerComponent.Cast(
			body.FindComponent(SCR_InventoryStorageManagerComponent));

		if (!manager)
			return NO_WEIGHT;

		return manager.GetTotalWeightOfAllStorages();
	}

	//------------------------------------------------------------------------------------------------
	static string WeightLabel(float kilograms)
	{
		return WeightDecimal(kilograms) + " kg";
	}

	//------------------------------------------------------------------------------------------------
	//! Two decimals, as on the inventory screen. Integer hundredths, because script formatting has no
	//! precision control ("12.399999"); without the padding 12.05 would read "12.5".
	protected static string WeightDecimal(float kilograms)
	{
		int hundredths = Math.Round(kilograms * 100);
		if (hundredths < 0)
			hundredths = 0;

		string fraction = (hundredths % 100).ToString();
		if (fraction.Length() < 2)
			fraction = "0" + fraction;

		return (hundredths / 100).ToString() + "." + fraction;
	}
}
