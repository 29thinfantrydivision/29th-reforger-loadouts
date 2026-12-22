//------------------------------------------------------------------------------------------------
//! Loaders for the Chungus shotguns, written against Chungus Core's API (a declared dependency).
//! Chungus keeps a shotgun's load twice: the engine magazine holds a COUNT, and a script-side
//! state holds which shell sits where (the pump's tube stack and chamber, the break action's
//! barrels). The gun fires and shows what the script state says, so a seat that only sets the
//! count fires the prefab's default shell whatever the player picked. These write both.
//!
//! An engine count of zero is never fielded on purpose: Chungus's engine deletes an empty
//! internal magazine and the reload then has nothing to fill (the 1.0.46 empty-tube bug).
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
//! Shared by the pump and the break action: one shell type per gun, the type the loaded mark
//! names, as many as the gun holds or as the kit carries, whichever is fewer - or, under a custom
//! load order, the shell RK29_LoadedPick.m_aSequence names per position.
[BaseContainerProps()]
class RK29_ChungusShotgunLoader : RK29_WeaponLoader
{
	// shell prefab -> its authored m_eShotgunAmmoType, 0 = none authored / unreadable
	protected static ref map<ResourceName, int> s_mShellTypeCache = new map<ResourceName, int>();

	//------------------------------------------------------------------------------------------------
	override bool TakesOver(RK29_ELoadedSeat seat)
	{
		return seat == RK29_ELoadedSeat.OWN_MUZZLE;
	}

	//------------------------------------------------------------------------------------------------
	override bool OffersLoadedPick(RK29_ELoadedSeat seat)
	{
		return seat == RK29_ELoadedSeat.OWN_MUZZLE;
	}

	//------------------------------------------------------------------------------------------------
	override bool OffersLoadOrder(RK29_ELoadedSeat seat)
	{
		return seat == RK29_ELoadedSeat.OWN_MUZZLE;
	}

	//------------------------------------------------------------------------------------------------
	//! The marked row while the kit carries any of it, else the default row, else the first row
	//! carried. Asks for a full gun; the core clamps that to the row's count, which is the partial
	//! load a short pick gets. Nothing carried at all = false: the gun keeps the tube it spawned
	//! with rather than be seated empty (the group's budget floor keeps that from happening).
	override bool PlanLoad(notnull RK29_LoadContext ctx)
	{
		// capacity counts the chambered round, as Chungus's m_iInternalMagCapacity does
		int room = RK29_LoadOrder.CapacityOf(ctx.m_sWeapon);
		if (room <= 0)
			return false;

		int entry = ctx.FallbackEntry();
		if (entry < 0)
			return false;

		ctx.m_iEntry = entry;
		ctx.m_iRounds = room;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! A zero-round order (ClearUnfedMuzzles: no group on this kit feeds the gun - an override that
	//! caps every shell at zero, or shells that do not load this session). Answered by leaving the
	//! gun as it spawned, full of its default shell: the alternative is the engine-empty tube.
	protected static bool IsZeroOrder(notnull RK29_SeatContext ctx)
	{
		return ctx.m_Order.m_iRounds <= 0;
	}

	//------------------------------------------------------------------------------------------------
	//! The well's magazine on the copy that owns it, else null. SetAmmoCount is master-only; the
	//! server's body and a client's local preview body both are.
	protected static BaseMagazineComponent OwnedTubeOf(notnull RK29_SeatContext ctx)
	{
		if (!ctx.m_Seated || !ctx.m_Weapon)
			return null;

		RplComponent rpl = RplComponent.Cast(ctx.m_Seated.FindComponent(RplComponent));
		if (rpl && rpl.IsProxy())
			return null;

		return BaseMagazineComponent.Cast(ctx.m_Seated.FindComponent(BaseMagazineComponent));
	}

	//------------------------------------------------------------------------------------------------
	//! The shell type the order's prefab authors, read off the prefab; a type this gun's shell
	//! config does not list, or none at all, falls to the gun's default shell.
	protected static BCC_ShotgunAmmoType ShellTypeOf(notnull IEntity weapon, ResourceName shell)
	{
		int type = AuthoredShellType(shell);
		if (type > 0 && BCC_Utils.GetShellEntry(weapon, type))
			return type;

		BCC_ShotgunMuzzleComponent muzzle = BCC_Utils.GetShotgunMuzzleCompFromWeaponEnt(weapon);
		if (muzzle && muzzle.GetDefaultShellType())
			return muzzle.GetDefaultShellType();

		return BCC_ShotgunAmmoType.BUCKSHOT_00;
	}

	//------------------------------------------------------------------------------------------------
	protected static BCC_ShotgunAmmoType ShellTypeAt(notnull RK29_SeatContext ctx, int position)
	{
		array<ResourceName> sequence = ctx.m_Order.m_aSequence;
		if (sequence && sequence.IsIndexValid(position))
			return ShellTypeOf(ctx.m_Weapon, sequence[position]);

		return ShellTypeOf(ctx.m_Weapon, ctx.m_Order.m_sPrefab);
	}

	//------------------------------------------------------------------------------------------------
	//! Subclass-aware: the shell's component is matched through the type system, never by name.
	protected static int AuthoredShellType(ResourceName shell)
	{
		if (shell == ResourceName.Empty)
			return 0;

		int type;
		if (s_mShellTypeCache.Find(shell, type))
			return type;

		type = 0;
		Resource res = Resource.Load(shell);
		if (res.IsValid())
		{
			IEntitySource src = res.GetResource().ToEntitySource();
			if (src)
			{
				for (int i = 0, n = src.GetComponentCount(); i < n; i++)
				{
					IEntityComponentSource comp = src.GetComponent(i);
					if (!comp)
						continue;

					typename compType = comp.GetClassName().ToType();
					if (compType && compType.IsInherited(BCC_ShotgunMagazineComponent))
					{
						comp.Get("m_eShotgunAmmoType", type);
						break;
					}
				}
			}
		}

		s_mShellTypeCache.Set(shell, type);
		return type;
	}
}

//------------------------------------------------------------------------------------------------
//! M870, Ithaca 37, Auto-5: tube stack and chamber, through Chungus's own restore entry point.
[BaseContainerProps()]
class RK29_ChungusPumpLoader : RK29_ChungusShotgunLoader
{
	//------------------------------------------------------------------------------------------------
	override bool Seat(notnull RK29_SeatContext ctx)
	{
		if (IsZeroOrder(ctx))
			return true;

		BaseMagazineComponent tube = OwnedTubeOf(ctx);
		if (!tube)
			return false;

		int rounds = Math.ClampInt(ctx.m_Order.m_iRounds, 0, tube.GetMaxAmmoCount());

		BCC_PumpShotgunAnimationComponent pump = BCC_PumpShotgunAnimationComponent.Cast(
			ctx.m_Weapon.FindComponent(BCC_PumpShotgunAnimationComponent));
		if (pump)
		{
			// one in the chamber, the rest in the tube
			array<BCC_ShotgunAmmoType> stack = {};
			for (int i = rounds - 1; i >= 1; i--)
			{
				stack.Insert(ShellTypeAt(ctx, i));
			}

			BCC_ShotgunAmmoType chambered = 0;
			if (rounds > 0)
				chambered = ShellTypeAt(ctx, 0);

			pump.SetInternalMagStack(stack, chambered);
		}
		else
		{
			Print(string.Format("[RK29] %1: the gun has no Chungus pump component - count set, shell"
				+ " type left to the gun", Type().ToString()), LogLevel.WARNING);
		}

		// SetInternalMagStack writes the count only where the magazine is the replication
		// authority; this agrees with it there and covers a local preview body it may skip
		tube.SetAmmoCount(rounds);
		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! Double barrel: each barrel's shell, through Chungus's own restore entry point.
[BaseContainerProps()]
class RK29_ChungusBreakActionLoader : RK29_ChungusShotgunLoader
{
	//------------------------------------------------------------------------------------------------
	override bool Seat(notnull RK29_SeatContext ctx)
	{
		if (IsZeroOrder(ctx))
			return true;

		BaseMagazineComponent tube = OwnedTubeOf(ctx);
		if (!tube)
			return false;

		int rounds = Math.ClampInt(ctx.m_Order.m_iRounds, 0, tube.GetMaxAmmoCount());

		BCC_BreakActionAnimationComponent action = BCC_BreakActionAnimationComponent.Cast(
			ctx.m_Weapon.FindComponent(BCC_BreakActionAnimationComponent));
		if (action)
		{
			// 8 bits per physical barrel, the low 6 the shell type, 0 = empty. A part load fills
			// the barrels that fire first, in Chungus's own fire order
			int encoded = 0;
			for (int pos = 0; pos < rounds; pos++)
			{
				int barrel = action.GetBarrelIndexForFireOrder(pos);
				if (barrel < 0 || barrel >= 4)
					continue;
				int shell = ShellTypeAt(ctx, pos);
				encoded |= (shell & 63) << (barrel * 8);
			}

			int sets = 0;
			if (IsMixedLoad(ctx, rounds))
			{
				for (int order = 0; order < rounds && order < 4; order++)
				{
					sets |= (ShellTypeAt(ctx, order) & 63) << (order * 8);
				}
			}

			if (ctx.m_iPlayerId > 0)
				action.ClaimPicksForPlayer(ctx.m_iPlayerId);

			// no barrel sets (0): the reload follows the sticky type, the shell fired first
			action.RestoreSavedBarrelState(encoded, sets, ShellTypeAt(ctx, 0));
		}
		else
		{
			Print(string.Format("[RK29] %1: the gun has no Chungus break-action component - count"
				+ " set, shell type left to the gun", Type().ToString()), LogLevel.WARNING);
		}

		tube.SetAmmoCount(rounds);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsMixedLoad(notnull RK29_SeatContext ctx, int rounds)
	{
		BCC_ShotgunAmmoType first = ShellTypeAt(ctx, 0);
		for (int pos = 1; pos < rounds; pos++)
		{
			if (ShellTypeAt(ctx, pos) != first)
				return true;
		}
		return false;
	}
}