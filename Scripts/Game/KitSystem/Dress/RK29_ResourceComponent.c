//------------------------------------------------------------------------------------------------
modded class SCR_ResourceComponent
{
	//------------------------------------------------------------------------------------------------
	override bool CanBeUsedByCharacter(notnull SCR_ChimeraCharacter character)
	{
		if (GetOwner().FindComponent(SCR_SupportStationGadgetComponent))
			return true;

		return super.CanBeUsedByCharacter(character);
	}
}
