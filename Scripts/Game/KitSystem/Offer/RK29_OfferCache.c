//------------------------------------------------------------------------------------------------
//! What was worked out from offers and holds until the tags change.
//------------------------------------------------------------------------------------------------
class RK29_OfferCache
{
	//! "<kit>|<wire>" -> the wire with every pick written out, and kit -> the same for no picks.
	static ref map<string, string> s_mExpandedWires = new map<string, string>();
	static ref map<string, string> s_mStandardWires = new map<string, string>();

	//! "<kit>|<RK29_KitPreset.PicksAndTags>" -> what changed since.
	static ref map<string, ref RK29_SavedKitDiff> s_mSavedKitDiffs = new map<string, ref RK29_SavedKitDiff>();

	//------------------------------------------------------------------------------------------------
	static void ForgetOffers()
	{
		s_mExpandedWires.Clear();
		s_mStandardWires.Clear();
		s_mSavedKitDiffs.Clear();
	}
}
