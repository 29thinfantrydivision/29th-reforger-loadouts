//------------------------------------------------------------------------------------------------
//! The root of a catalog file or a roster.
//------------------------------------------------------------------------------------------------
[BaseContainerProps()]
class RK29_Catalog
{
	//------------------------------------------------------------------------------------------------
	//! Puts everything this file holds into the setup. `source` is the file, for a message.
	void MergeInto(notnull RK29_KitSetup setup, ResourceName source);
}
