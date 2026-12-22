//------------------------------------------------------------------------------------------------
//! Loaders for the Chungus shotguns, written against Chungus Core's API (a declared dependency). Chungus
//! keeps a round count in the engine magazine and which shell sits where in script state. The gun fires what
//! the script state says, so a loader that only sets the count fires the default shell: write both.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
//! One shell type per gun, the one marked as loaded, or a shell per position under a custom load order
//! (RK29_LoadedPick.m_aSequence).
[BaseContainerProps()]
class RK29_ChungusShotgunLoader : RK29_WeaponLoader
{
	// shell prefab -> its m_eShotgunAmmoType, 0 = none stated or unreadable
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
	//! Asks for a full gun; the caller clamps that to what the kit carries. False when it carries nothing:
	//! the gun keeps the shells it spawned with.
	override bool PlanLoad(notnull RK29_LoadContext ctx)
	{
		// counts the chambered round, as Chungus's m_iInternalMagCapacity does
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
	//! No group feeds the gun (RK29_ChamberOrders.ClearUnfedMuzzles). It is left as it spawned: Chungus
	//! deletes an internal magazine whose engine count is zero, and a reload then has nothing to fill.
	protected static bool IsZeroOrder(notnull RK29_SeatContext ctx)
	{
		return ctx.m_Order.m_iRounds <= 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Null on a proxy: SetAmmoCount only works on the copy that owns the magazine.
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
	//! A shell type this gun's shell config does not list falls to the gun's default shell.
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
	//! Matches the shell's component through the type system, so a subclass counts too.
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

		// SetInternalMagStack writes the count only on the replication authority; a local preview body may
		// need this
		tube.SetAmmoCount(rounds);
		return true;
	}
}

//------------------------------------------------------------------------------------------------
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
			// 8 bits per barrel: the low 6 are the shell type, 0 = empty. A part load fills the barrels that
			// fire first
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

			// sets 0 = no shell set per barrel: the reload follows the sticky type, the shell fired first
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