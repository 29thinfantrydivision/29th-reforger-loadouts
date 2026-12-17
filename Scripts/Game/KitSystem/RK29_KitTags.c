//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_TagDef
{
	[Attribute(desc: "The tag's name, lower case, e.g. heavy_anti_tank. A gun type or an item type in lower case is a tag already, and gets a line here only to contain other tags, to sit inside one, or to start off", category: "29th")]
	string m_sId;

	[Attribute(desc: "Tags inside this one: taking it away or giving it back reaches them too, and everything inside them. anti_tank contains light_anti_tank and heavy_anti_tank. A tag sits inside one tag only", category: "29th")]
	ref array<ref RK29_TagDef> m_aContains;

	[Attribute(desc: "Tags written elsewhere in the catalog that switching this one reaches as well, for a tag that belongs in two groups. Names, not lines", category: "29th")]
	ref array<string> m_aAlsoReaches;

	[Attribute("0", desc: "Gear with this tag is in no kit until a script gives the tag back. For gear that is ready but not handed out", category: "29th")]
	bool m_bOffAtStart;

	[Attribute("0", desc: "Listed on the Loadouts page of the Game Master's 29th Menu. Unticked tags are listed there only under Show every tag, or once switched, and stay switchable by /kittag and script", category: "29th")]
	bool m_bShowInGmMenu;

	//------------------------------------------------------------------------------------------------
	void CollectInto(notnull array<ref RK29_TagDef> outDefs)
	{
		outDefs.Insert(this);
		if (!m_aContains)
			return;

		foreach (RK29_TagDef inner : m_aContains)
		{
			if (inner)
				inner.CollectInto(outDefs);
		}
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class RK29_TagCatalog
{
	[Attribute(desc: "Tags", category: "29th")]
	ref array<ref RK29_TagDef> m_aTags;
}

//------------------------------------------------------------------------------------------------
//! One switch: a tag on or off for one side or all ("") and one role or all ("").
class RK29_TagRule
{
	string m_sTag;
	bool m_bOn;
	string m_sFactionKey;
	string m_sRole;

	//------------------------------------------------------------------------------------------------
	bool Reaches(string tag, string factionKey, string role)
	{
		return m_sTag == tag && (m_sFactionKey == "" || m_sFactionKey == factionKey)
			&& (m_sRole == "" || m_sRole == role);
	}

	//------------------------------------------------------------------------------------------------
	//! This rule reaches every kit `other` does, so `other` can never decide anything again.
	bool Covers(notnull RK29_TagRule other)
	{
		return Reaches(other.m_sTag, other.m_sFactionKey, other.m_sRole);
	}
}

//------------------------------------------------------------------------------------------------
//! Every switch made this session, oldest first: the last one that reaches a kit decides.
class RK29_TagRules
{
	static const string RULE_SEPARATOR = ";";
	static const string FIELD_SEPARATOR = ":";

	protected ref array<ref RK29_TagRule> m_aRules = {};

	//------------------------------------------------------------------------------------------------
	//! `onAtStart` is what the catalog says with no switch made: a switch for everybody that only
	//! says that again is dropped rather than kept.
	void Switch(string tag, bool on, string factionKey, string role, bool onAtStart)
	{
		RK29_TagRule rule = new RK29_TagRule();
		rule.m_sTag = tag;
		rule.m_bOn = on;
		rule.m_sFactionKey = factionKey;
		rule.m_sRole = role;

		for (int i = m_aRules.Count() - 1; i >= 0; i--)
		{
			if (rule.Covers(m_aRules[i]))
				m_aRules.RemoveOrdered(i);
		}

		if (factionKey == "" && role == "" && on == onAtStart)
			return;

		m_aRules.Insert(rule);
	}

	//------------------------------------------------------------------------------------------------
	bool IsOn(string tag, bool onAtStart, string factionKey, string role)
	{
		bool on = onAtStart;
		foreach (RK29_TagRule rule : m_aRules)
		{
			if (rule.Reaches(tag, factionKey, role))
				on = rule.m_bOn;
		}
		return on;
	}

	//------------------------------------------------------------------------------------------------
	void CollectTags(notnull array<string> outTags)
	{
		foreach (RK29_TagRule rule : m_aRules)
		{
			if (!outTags.Contains(rule.m_sTag))
				outTags.Insert(rule.m_sTag);
		}
	}

	//------------------------------------------------------------------------------------------------
	int Count()
	{
		return m_aRules.Count();
	}

	//------------------------------------------------------------------------------------------------
	RK29_TagRule RuleAt(int i)
	{
		return m_aRules[i];
	}

	//------------------------------------------------------------------------------------------------
	bool RemoveRecord(string record)
	{
		for (int i = m_aRules.Count() - 1; i >= 0; i--)
		{
			if (RecordOf(m_aRules[i]) != record)
				continue;
			m_aRules.RemoveOrdered(i);
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static string RecordOf(notnull RK29_TagRule rule)
	{
		string on = "0";
		if (rule.m_bOn)
			on = "1";
		return rule.m_sTag + FIELD_SEPARATOR + on + FIELD_SEPARATOR + rule.m_sFactionKey + FIELD_SEPARATOR
			+ rule.m_sRole;
	}

	//------------------------------------------------------------------------------------------------
	//! "tag:1:US:rifleman;tag:0::" - the lint keeps ':' and ';' out of tags and roles.
	string ToWire()
	{
		string wire;
		foreach (RK29_TagRule rule : m_aRules)
		{
			if (wire != "")
				wire += RULE_SEPARATOR;
			wire += RecordOf(rule);
		}
		return wire;
	}

	//------------------------------------------------------------------------------------------------
	//! "" is "every side" and "every role". Nothing proves Split keeps TRAILING empty fields, so a
	//! short record is padded rather than dropped (RK29_QuickBar.Decode does the same).
	void FromWire(string wire)
	{
		m_aRules.Clear();
		array<string> records = {};
		wire.Split(RULE_SEPARATOR, records, true);
		foreach (string record : records)
		{
			array<string> fields = {};
			record.Split(FIELD_SEPARATOR, fields, false);
			if (fields.Count() < 2 || fields.Count() > 4 || fields[0] == "")
				continue;
			while (fields.Count() < 4)
			{
				fields.Insert("");
			}

			RK29_TagRule rule = new RK29_TagRule();
			rule.m_sTag = fields[0];
			rule.m_bOn = fields[1] == "1";
			rule.m_sFactionKey = fields[2];
			rule.m_sRole = fields[3];
			m_aRules.Insert(rule);
		}
	}
}

//------------------------------------------------------------------------------------------------
//! What tags gear has, which are off for a kit, and the server calls that switch them.
class RK29_KitTags
{
	static const string MAGNIFIED = "magnified_sight";
	static const string DONOR = "donor";

	//! A word in a switch that means every side or every role.
	static const string EVERY = "all";

	protected static const string USAGE = "/kittag add|remove <tag> [side|all] [role|all], /kittag reset, /kittag list, /kittag tags";
	protected static const string NOT_SWITCHED_HERE = "tags are switched on the server of a Game Master game mode";
	protected static const string NO_RIGHTS = "Switching kit tags needs an admin or a Game Master";

	//============================================================================================
	// Switching - server
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	//! Gives gear with this tag back to a side ("" = every side) and a role ("" = every role).
	//! Answers "" when done, else why not.
	static string Add_S(string tag, string factionKey = "", string role = "")
	{
		return Switch_S(tag, true, factionKey, role);
	}

	//------------------------------------------------------------------------------------------------
	//! Takes gear with this tag away from a side ("" = every side) and a role ("" = every role).
	//! Answers "" when done, else why not.
	static string Remove_S(string tag, string factionKey = "", string role = "")
	{
		return Switch_S(tag, false, factionKey, role);
	}

	//------------------------------------------------------------------------------------------------
	//! Every switch undone: the tags are as the catalog says. Answers "" when done, else why not.
	static string Reset_S()
	{
		SCR_GameModeEditor gm = Holder();
		if (!Replication.IsServer() || !gm)
			return NOT_SWITCHED_HERE;

		gm.RK29_SetTagWire_S("");
		Print("[RK29] kit tags: reset to the catalog", LogLevel.NORMAL);
		return "";
	}

	//------------------------------------------------------------------------------------------------
	protected static string Switch_S(string tag, bool on, string factionKey, string role)
	{
		SCR_GameModeEditor gm = Holder();
		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (!Replication.IsServer() || !gm || !mgr || !mgr.Setup())
			return NOT_SWITCHED_HERE;

		RK29_TagRules rules = new RK29_TagRules();
		rules.FromWire(gm.RK29_GetTagWire());
		string refused = SwitchIn(mgr.Setup(), rules, tag, on, factionKey, role);
		if (refused != "")
			return refused;

		gm.RK29_SetTagWire_S(rules.ToWire());
		Print(string.Format("[RK29] kit tags: %1", Describe(tag, on, factionKey, role)), LogLevel.NORMAL);
		return "";
	}

	//------------------------------------------------------------------------------------------------
	static string SwitchIn(notnull RK29_KitSetup setup, notnull RK29_TagRules rules, string tag, bool on,
		string factionKey, string role)
	{
		if (!IsKnown(setup, tag))
			return "there is no tag called '" + tag + "'";
		if (factionKey != "" && !IsSide(setup, factionKey))
			return "there is no side called '" + factionKey + "'";
		if (role != "" && !IsRole(setup, role))
			return "there is no role called '" + role + "'";

		array<string> tags = {};
		Expand(setup, tag, tags);
		foreach (string t : tags)
		{
			rules.Switch(t, on, factionKey, role, OnAtStart(setup, t));
		}

		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! A chat line after "/kittag" from this player, carried out if they may switch tags. Answers
	//! what to tell them.
	static string Ask_S(int playerId, string line)
	{
		if (MaySwitch_S(playerId))
			return Command_S(line);
		return NO_RIGHTS;
	}

	//------------------------------------------------------------------------------------------------
	//! A chat line after "/kittag", from a player Ask_S has already let switch tags. Answers what
	//! to tell them.
	protected static string Command_S(string line)
	{
		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (!mgr || !mgr.Setup())
			return "the kit system has not started";
		RK29_KitSetup setup = mgr.Setup();

		array<string> words = {};
		line.Split(" ", words, true);
		if (words.IsEmpty())
			return USAGE;

		string verb = words[0];
		verb.ToLower();
		if (verb == "reset")
		{
			string why = Reset_S();
			if (why != "")
				return why;
			return "Every tag is as the catalog says again";
		}

		if ((verb != "add" && verb != "remove") || words.Count() < 2 || words.Count() > 4)
			return USAGE;

		string tag = words[1];
		tag.ToLower();

		string factionKey;
		string role;
		for (int i = 2, n = words.Count(); i < n; i++)
		{
			string asSide = words[i];
			asSide.ToUpper();
			string asRole = words[i];
			asRole.ToLower();
			if (asRole == EVERY)
				continue;
			if (factionKey == "" && IsSide(setup, asSide))
				factionKey = asSide;
			else if (role == "" && IsRole(setup, asRole))
				role = asRole;
			else
				return "'" + words[i] + "' is not a side or a role";
		}

		bool on = verb == "add";
		string refused;
		if (on)
			refused = Add_S(tag, factionKey, role);
		else
			refused = Remove_S(tag, factionKey, role);
		if (refused != "")
			return refused;
		return Describe(tag, on, factionKey, role) + ". Gear already worn stays until the kit is issued again";
	}

	//------------------------------------------------------------------------------------------------
	//! Admins and anyone holding a full Game Master editor. Anyone at all in Workbench, where the
	//! test session's player is often neither.
	protected static bool MaySwitch_S(int playerId)
	{
		bool anyone = false;
#ifdef WORKBENCH
		anyone = true;
#endif
		if (anyone || SCR_Global.IsAdmin(playerId))
			return true;

		SCR_EditorManagerCore core = SCR_EditorManagerCore.Cast(
			SCR_EditorManagerCore.GetInstance(SCR_EditorManagerCore));
		if (!core)
			return false;
		SCR_EditorManagerEntity editor = core.GetEditorManager(playerId);
		return editor && !editor.IsLimited();
	}

	//============================================================================================
	// Reading - every machine
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	//! The chat lines answered where they are typed, since the switches reach every machine: help,
	//! what is switched, and every tag, side and role. "" for a line the server has to answer.
	static string LocalAnswer(string line)
	{
		array<string> words = {};
		line.Split(" ", words, true);
		string verb;
		if (!words.IsEmpty())
		{
			verb = words[0];
			verb.ToLower();
		}

		bool known = verb == "add" || verb == "remove" || verb == "reset" || verb == "list"
			|| verb == "tags";
		if (!known)
			return USAGE;

		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (!mgr || !mgr.Setup())
			return "";
		RK29_KitSetup setup = mgr.Setup();

		if (verb == "list")
			return SwitchedList(setup);
		if (verb == "tags")
			return NameList(setup);
		return "";
	}

	//------------------------------------------------------------------------------------------------
	static void ShowChatLine(string text)
	{
		SCR_ChatPanelManager chat = SCR_ChatPanelManager.GetInstance();
		if (chat)
			chat.ShowHelpMessage(text);
	}

	//------------------------------------------------------------------------------------------------
	//! Every offer any machine cached was built under the old switches.
	static void OnChanged()
	{
		RK29_KitResolve.ForgetOffers();

		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (mgr)
			mgr.OnTagsChanged();

		GM29_ModSettingsRegistry.RequestRefresh(RK29_TagSettingsPage.PAGE_ID);
	}

	//------------------------------------------------------------------------------------------------
	static bool IsOnIn(notnull RK29_KitSetup setup, notnull RK29_TagRules rules, string tag, string factionKey,
		string role)
	{
		return rules.IsOn(tag, OnAtStart(setup, tag), factionKey, role);
	}

	//------------------------------------------------------------------------------------------------
	protected static string SwitchedList(notnull RK29_KitSetup setup)
	{
		array<string> lines = {};
		foreach (RK29_TagDef def : setup.m_aTagDefs)
		{
			if (def && def.m_bOffAtStart)
				lines.Insert(def.m_sId + " is off at start");
		}

		RK29_TagRules rules = Rules();
		if (rules)
		{
			for (int i = 0, n = rules.Count(); i < n; i++)
			{
				RK29_TagRule rule = rules.RuleAt(i);
				lines.Insert(Describe(rule.m_sTag, rule.m_bOn, rule.m_sFactionKey, rule.m_sRole));
			}
		}

		if (lines.IsEmpty())
			return "No tag is switched: every kit has all its gear";
		return SCR_StringHelper.Join("\n", lines);
	}

	//------------------------------------------------------------------------------------------------
	protected static string NameList(notnull RK29_KitSetup setup)
	{
		array<string> tags = {};
		AllTags(setup, tags);

		array<string> sides = {};
		array<string> roles = {};
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			if (cls.m_sSideFactionKey != "" && !sides.Contains(cls.m_sSideFactionKey))
				sides.Insert(cls.m_sSideFactionKey);
			string role = RoleOf(cls);
			if (role != "" && !roles.Contains(role))
				roles.Insert(role);
		}

		return "Tags: " + SCR_StringHelper.Join(", ", tags) + "\nSides: " + SCR_StringHelper.Join(", ", sides)
			+ "\nRoles: " + SCR_StringHelper.Join(", ", roles);
	}

	//------------------------------------------------------------------------------------------------
	static string Describe(string tag, bool on, string factionKey, string role)
	{
		string who = "every side";
		if (factionKey != "")
			who = factionKey;
		if (role != "")
			who += ", " + role;
		else
			who += ", every role";

		if (on)
			return string.Format("%1 given back to %2", tag, who);
		return string.Format("%1 taken away from %2", tag, who);
	}

	//------------------------------------------------------------------------------------------------
	//! The tags off for this side and role now, the catalog's off-at-start ones included.
	static void CollectOff(notnull RK29_KitSetup setup, string factionKey, string role,
		notnull array<string> outTags)
	{
		RK29_TagRules rules = Rules();

		array<string> offAtStart = setup.OffAtStartTags();
		foreach (string startOff : offAtStart)
		{
			if (outTags.Contains(startOff))
				continue;
			if (!rules || !rules.IsOn(startOff, false, factionKey, role))
				outTags.Insert(startOff);
		}

		if (!rules)
			return;

		array<string> switched = {};
		rules.CollectTags(switched);
		foreach (string tag : switched)
		{
			if (!outTags.Contains(tag) && !rules.IsOn(tag, !offAtStart.Contains(tag), factionKey, role))
				outTags.Insert(tag);
		}
	}

	//------------------------------------------------------------------------------------------------
	static RK29_TagRules Rules()
	{
		SCR_GameModeEditor gm = Holder();
		if (!gm)
			return null;
		return gm.RK29_GetTagRules();
	}

	//------------------------------------------------------------------------------------------------
	//! The game mode that holds the switches, null outside a Game Master game mode.
	protected static SCR_GameModeEditor Holder()
	{
		return SCR_GameModeEditor.Cast(GetGame().GetGameMode());
	}

	//------------------------------------------------------------------------------------------------
	protected static bool OnAtStart(notnull RK29_KitSetup setup, string tag)
	{
		array<string> offAtStart = setup.OffAtStartTags();
		return !offAtStart.Contains(tag);
	}

	//------------------------------------------------------------------------------------------------
	//! The tag, every tag inside it and every tag it also reaches, each once.
	static void Expand(notnull RK29_KitSetup setup, string tag, notnull array<string> outTags)
	{
		if (tag == "" || outTags.Contains(tag))
			return;

		outTags.Insert(tag);
		RK29_TagDef def = setup.FindTagDef(tag);
		if (!def)
			return;

		if (def.m_aContains)
		{
			foreach (RK29_TagDef inner : def.m_aContains)
			{
				if (inner)
					Expand(setup, inner.m_sId, outTags);
			}
		}

		if (def.m_aAlsoReaches)
		{
			foreach (string other : def.m_aAlsoReaches)
			{
				Expand(setup, other, outTags);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	static bool IsKnown(notnull RK29_KitSetup setup, string tag)
	{
		return setup.FindTagDef(tag) != null || IsBuiltIn(setup, tag);
	}

	//------------------------------------------------------------------------------------------------
	//! A tag gear has without anyone writing it: a gun type, an item type, magnified_sight, donor.
	static bool IsBuiltIn(notnull RK29_KitSetup setup, string tag)
	{
		if (tag == "")
			return false;
		array<string> builtIns = {};
		CollectBuiltIns(setup, builtIns);
		return builtIns.Contains(tag);
	}

	//------------------------------------------------------------------------------------------------
	//! Every name a switch takes, catalog first.
	protected static void AllTags(notnull RK29_KitSetup setup, notnull array<string> outTags)
	{
		foreach (RK29_TagDef def : setup.m_aTagDefs)
		{
			if (def && def.m_sId != "" && !outTags.Contains(def.m_sId))
				outTags.Insert(def.m_sId);
		}

		CollectBuiltIns(setup, outTags);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectBuiltIns(notnull RK29_KitSetup setup, notnull array<string> outTags)
	{
		array<int> values = {};
		SCR_Enum.GetEnumValues(RK29_EGunType, values);
		foreach (int value : values)
		{
			if (value == RK29_EGunType.NONE)
				continue;
			string typeTag = GunTypeTag(value);
			if (!outTags.Contains(typeTag))
				outTags.Insert(typeTag);
		}

		foreach (RK29_ItemType type : setup.m_aItemTypes)
		{
			if (type && type.m_sId != "" && !outTags.Contains(type.m_sId))
				outTags.Insert(type.m_sId);
		}

		outTags.Insert(MAGNIFIED);
		outTags.Insert(DONOR);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsSide(notnull RK29_KitSetup setup, string factionKey)
	{
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (cls && cls.m_sSideFactionKey == factionKey)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsRole(notnull RK29_KitSetup setup, string role)
	{
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (cls && RoleOf(cls) == role)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static string RoleOf(notnull RK29_ClassSetup cls)
	{
		if (cls.m_sComposition == ResourceName.Empty)
			return "";
		RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
		if (!comp)
			return "";
		return comp.m_sRole;
	}

	//------------------------------------------------------------------------------------------------
	protected static string GunTypeTag(RK29_EGunType type)
	{
		string tag = typename.EnumToString(RK29_EGunType, type);
		tag.ToLower();
		return tag;
	}

	//------------------------------------------------------------------------------------------------
	//! Every tag a row has in list `g`: its own, its payload's, and what the payload says it is.
	//! `ownerWeapon` is the gun whose list this is, "" for a kit's own list.
	static void TagsOf(notnull RK29_KitSetup setup, RK29_ResolvedGroup g,
		notnull RK29_ChoiceEntryBase e, string ownerWeapon, notnull array<string> outTags)
	{
		AddAll(e.m_aTags, outTags);
		if (e.m_bDonorOnly)
			outTags.Insert(DONOR);

		RK29_EntryWeapon weapon = RK29_EntryWeapon.Cast(e);
		if (weapon)
		{
			RK29_WeaponDef def = setup.FindWeaponDef(weapon.m_sWeapon);
			if (!def)
				return;
			if (def.m_eType != RK29_EGunType.NONE)
				outTags.Insert(GunTypeTag(def.m_eType));
			AddAll(def.m_aTags, outTags);
			return;
		}

		RK29_EntryAttachment att = RK29_EntryAttachment.Cast(e);
		if (att)
		{
			RK29_AttachmentDef adef = setup.FindAttachmentDef(att.m_sAttachment);
			if (adef)
				AttachmentTagsOf(adef, g, outTags);
			return;
		}

		RK29_EntryGarment garment = RK29_EntryGarment.Cast(e);
		if (garment)
		{
			RK29_GarmentDef gdef = setup.FindGarmentDef(garment.m_sGarment);
			if (gdef)
				AddAll(gdef.m_aTags, outTags);
			return;
		}

		RK29_EntryItem item = RK29_EntryItem.Cast(e);
		if (item)
			ItemTagsOf(setup, item, ownerWeapon, outTags);
	}

	//------------------------------------------------------------------------------------------------
	static void AttachmentTagsOf(notnull RK29_AttachmentDef def, RK29_ResolvedGroup g,
		notnull array<string> outTags)
	{
		AddAll(def.m_aTags, outTags);
		if (def.m_bMagnified && (!g || !g.m_bMagnifiedExempt))
			outTags.Insert(MAGNIFIED);
	}

	//------------------------------------------------------------------------------------------------
	//! The type by the precedence RK29_KitCompose.EmitCarriedRow packs by: the row's own beside a
	//! prefab, an item's, then the gun's ammunition type.
	protected static void ItemTagsOf(notnull RK29_KitSetup setup, notnull RK29_EntryItem item,
		string ownerWeapon, notnull array<string> outTags)
	{
		RK29_WeaponDef gun = setup.FindWeaponDef(ownerWeapon);
		bool ofTheGun = item.m_sAlias != "" && RK29_KitCompose.DeclaresAmmo(gun, item.m_sAlias);

		string ammoName;
		if (item.m_sPrefab == ResourceName.Empty)
		{
			if (ofTheGun)
				ammoName = item.m_sAlias;
			else if (item.m_sAlias == "")
				ammoName = item.m_sVariant;
		}
		AddAll(setup.FindAmmoTags(ammoName), outTags);

		string typeId = item.m_sType;
		if (item.m_sAlias != "" && !ofTheGun)
		{
			RK29_ItemAlias alias = setup.FindAlias(item.m_sAlias);
			if (alias)
			{
				AddAll(alias.m_aTags, outTags);
				if (item.m_sPrefab == ResourceName.Empty)
					typeId = alias.m_sType;
			}
		}
		if (typeId == "" && gun)
			typeId = gun.m_sAmmoType;

		if (typeId != "" && !outTags.Contains(typeId))
			outTags.Insert(typeId);
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddAll(array<string> tags, notnull array<string> outTags)
	{
		if (!tags)
			return;
		foreach (string tag : tags)
		{
			if (tag != "" && !outTags.Contains(tag))
				outTags.Insert(tag);
		}
	}
}
