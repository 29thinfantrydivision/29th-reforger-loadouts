//------------------------------------------------------------------------------------------------
//! Deploy menu preview of the Current Kit row: a body of our own, dressed the way the F4 menu dresses its
//! mannequin (RK29_MannequinDress.ApplyLoaded). Other rows keep vanilla's.
//------------------------------------------------------------------------------------------------
modded class SCR_LoadoutPreviewComponent
{
	//! Null while another row is shown. Every dress needs a fresh body: see RK29_MannequinDress.ApplyLoaded.
	protected IEntity m_RK29PreviewBody;

	//! What m_RK29PreviewBody is dressed from, "" without one. Opening the deploy menu asks for the same
	//! preview four times, and each would otherwise be a full dress.
	protected string m_sRK29PreviewSig;

	//------------------------------------------------------------------------------------------------
	override IEntity SetPreviewedLoadout(notnull SCR_BasePlayerLoadout loadout, PreviewRenderAttributes attributes = null)
	{
		IEntity ent = super.SetPreviewedLoadout(loadout, attributes);
		// vanilla declined the call (m_bReloadLoadout): leave what is on screen
		if (!ent)
			return ent;

		RK29_ResolvedKit resolved = RK29_StashedLoadoutUIInfo.ResolvePreviewLoadout(loadout);
		if (!resolved)
		{
			RK29_ClearPreviewBody();
			return ent;
		}

		if (!m_PreviewManager || !m_wPreview)
			return ent;

		// already dressed, but super has just put vanilla's undressed body in the widget: hand ours back
		string sig = RK29_PreviewSignature(loadout, resolved.m_Kit);
		if (sig == m_sRK29PreviewSig && m_RK29PreviewBody && !m_RK29PreviewBody.IsDeleted())
		{
			m_PreviewManager.SetPreviewItem(m_wPreview, m_RK29PreviewBody, attributes, true);
			return m_RK29PreviewBody;
		}

		IEntity body = RK29_SpawnPreviewBody(loadout.GetLoadoutResource());
		if (!body)
			return ent;

		RK29_MannequinDress.ApplyLoaded(body, resolved,
			"deploy preview '" + RK29_StashedLoadoutUIInfo.ResolveName(loadout) + "'");

		// present the new body before deleting the old one, or the preview renders a deleted entity
		m_PreviewManager.SetPreviewItem(m_wPreview, body, attributes, true);

		RK29_ClearPreviewBody();
		m_RK29PreviewBody = body;
		m_sRK29PreviewSig = sig;
		return body;
	}

	//------------------------------------------------------------------------------------------------
	//! Everything ResolvePreviewLoadout reads. A dress too many is cheap; a missed change shows the wrong
	//! soldier.
	protected string RK29_PreviewSignature(notnull SCR_BasePlayerLoadout loadout,
		notnull RK29_KitStruct kit)
	{
		string prefab = loadout.GetLoadoutResource();
		return prefab + "|" + kit.m_sKitName + "|" + RK29_LocalStash.Kit() + "|"
			+ RK29_LocalStash.Picks();
	}

	//------------------------------------------------------------------------------------------------
	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);
		RK29_ClearPreviewBody();
	}

	//------------------------------------------------------------------------------------------------
	//! No super call: the parent does not define this event, and vanilla's own overrides of it do not chain
	//! either.
	override void HandlerDeattached(Widget w)
	{
		RK29_ClearPreviewBody();
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity RK29_SpawnPreviewBody(ResourceName prefab)
	{
		if (prefab == ResourceName.Empty)
			return null;

		Resource res = Resource.Load(prefab);
		if (!res.IsValid())
		{
			Print(string.Format("[RK29] deploy preview: body prefab did not load - %1", prefab),
				LogLevel.WARNING);
			return null;
		}

		BaseWorld world = RK29_MannequinDress.PreviewWorld(m_PreviewManager, prefab);
		if (!world)
			return null;

		return GetGame().SpawnEntityPrefabLocal(res, world);
	}

	//------------------------------------------------------------------------------------------------
	//! Safe to call twice, and on a body something else has already deleted, hence IsDeleted.
	protected void RK29_ClearPreviewBody()
	{
		m_sRK29PreviewSig = "";

		if (!m_RK29PreviewBody)
			return;

		if (!m_RK29PreviewBody.IsDeleted())
			SCR_EntityHelper.DeleteEntityAndChildren(m_RK29PreviewBody);

		m_RK29PreviewBody = null;
	}
}
