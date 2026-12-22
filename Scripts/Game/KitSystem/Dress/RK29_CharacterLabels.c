//------------------------------------------------------------------------------------------------
//! Makes a kit's traits all of a body's labels. Vanilla adds a body's own list to the labels in its prefab,
//! so a medic re-kitted as a rifleman would stay a medic. Also replicates which kit a body wears.
//------------------------------------------------------------------------------------------------
modded class SCR_EditableCharacterComponent
{
	[RplProp()]
	protected bool m_bRK29_TraitsAuthoritative;

	//! RK29_Kit.m_iIndex. It is on the body because SetInfoInstance is a local call, so every machine stamps
	//! for itself, and an entity's own field cannot arrive after the entity.
	[RplProp(onRplName: "RK29_OnKitIndexChanged")]
	protected int m_iRK29_KitIndex = -1;

	//------------------------------------------------------------------------------------------------
	//! Server only. Labels and index go in one bump, so they cannot arrive apart. An empty list means the kit
	//! grants nothing; kitIndex -1 means no kit.
	void RK29_SetTraits_S(notnull array<EEditableEntityLabel> labels, int kitIndex)
	{
		m_aCustomInstanceLabels = labels;
		m_bRK29_TraitsAuthoritative = true;
		m_iRK29_KitIndex = kitIndex;
		Replication.BumpMe();

		// the authority gets no Rpl callback for its own write
		RK29_OnKitIndexChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! onRplName fires for changes only, not for the state a proxy starts with, so RplLoad calls this too.
	void RK29_OnKitIndexChanged()
	{
		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (mgr)
			mgr.Kits().Stamp(this, m_iRK29_KitIndex);
	}

	//------------------------------------------------------------------------------------------------
	//! -1 until a kit has been applied to this body.
	int RK29_GetKitIndex()
	{
		return m_iRK29_KitIndex;
	}

	//------------------------------------------------------------------------------------------------
	//! Before vanilla's data, so the body has its kit when super.RplLoad registers it with the editor core.
	//! RplLoad must read in the same order.
	override bool RplSave(ScriptBitWriter writer)
	{
		writer.WriteInt(m_iRK29_KitIndex);
		return super.RplSave(writer);
	}

	//------------------------------------------------------------------------------------------------
	override bool RplLoad(ScriptBitReader reader)
	{
		if (!reader.ReadInt(m_iRK29_KitIndex))
			return false;

		RK29_OnKitIndexChanged();
		return super.RplLoad(reader);
	}

	//------------------------------------------------------------------------------------------------
	override bool GetAllCharacterLabels(notnull out array<EEditableEntityLabel> labels)
	{
		if (!m_bRK29_TraitsAuthoritative)
			return super.GetAllCharacterLabels(labels);

		GetCustomCharacterLabels(labels);
		return !labels.IsEmpty();
	}
}
