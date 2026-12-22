//------------------------------------------------------------------------------------------------
//! What was worked out from offers and holds until the tags change.
//------------------------------------------------------------------------------------------------
class RK29_OfferCache
{
	//! "<kit>|<wire>" -> ExpandedWire, and kit -> the empty list's expansion. Only a tag switch changes
	//! them inside a session (ForgetOffers); each uncached answer builds a whole offer.
	static ref map<string, string> s_mExpandedWires = new map<string, string>();
	static ref map<string, string> s_mStandardWires = new map<string, string>();

	//------------------------------------------------------------------------------------------------
	//! Every cached answer an offer build gave. A tag switch calls this: it changes what each kit
	//! offers.
	static void ForgetOffers()
	{
		s_mExpandedWires.Clear();
		s_mStandardWires.Clear();
	}
}
