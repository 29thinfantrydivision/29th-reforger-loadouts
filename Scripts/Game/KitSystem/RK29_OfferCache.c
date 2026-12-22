//------------------------------------------------------------------------------------------------
//! What was worked out from offers and holds until the tags change.
//------------------------------------------------------------------------------------------------
class RK29_OfferCache
{
	//! "<kit>|<wire>" -> ExpandedWire, and kit -> the empty list's expansion. Only a tag switch changes
	//! them inside a session (ForgetOffers); each uncached answer builds a whole offer.
	static ref map<string, string> s_mExpandedWires = new map<string, string>();
	static ref map<string, string> s_mStandardWires = new map<string, string>();

	//! kit name -> MagnifiedCount at the authored defaults, the one magnified answer worth a
	//! session key. A pick wire is not worth one: it carries every count and face paint the kit
	//! offers, so two players on the same scope key differently and nothing is ever shared.
	//! Repetition per PLAYER is RK29_KitManager's memo to answer, not this map.
	static ref map<string, int> s_mStandardMagnified = new map<string, int>();

	//------------------------------------------------------------------------------------------------
	//! The complaint ledger and the cached offers. Called at every world start beside
	//! RK29_KitCompose.ClearCaches, so a config fixed between sessions is read afresh.
	static void ClearSessionState()
	{
		RK29_KitResolve.s_aComplained.Clear();
		ForgetOffers();
	}

	//------------------------------------------------------------------------------------------------
	//! Every cached answer an offer build gave. A tag switch calls this: it changes what each kit
	//! offers.
	static void ForgetOffers()
	{
		s_mExpandedWires.Clear();
		s_mStandardWires.Clear();
		s_mStandardMagnified.Clear();
	}
}
