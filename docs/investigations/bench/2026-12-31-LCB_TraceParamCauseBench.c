//------------------------------------------------------------------------------------------------
//! Local benchmark: what makes a reused TraceParam slow down? Same settings as LC_Occlusion
//! (DEFAULT | ANY_CONTACT, Projectile layer, script filter). Variants differ only in the param's lifetime
//! and in how the exclude list is handed over. Never published. Armed by -lcBenchTraceParam.
//! Run 1 (31 Dec, empty exclude only) found no slowdown; the long bench with two characters excluded did.
modded class ArmaReforgerScripted
{
	override bool OnGameStart()
	{
		bool result = super.OnGameStart();
		if (System.IsCLIParam("lcBenchTraceParam") && RplSession.Mode() != RplMode.Client)
			GetCallqueue().CallLater(LCB_TraceParamBench.WaitForWorld, 1000, true);

		return result;
	}
}

class LCB_TraceVariant : LC_Occlusion
{
	//! The reused param LC_Occlusion had up to 2.0.8, kept here so the variants can compare
	protected ref TraceParam m_Trace = new TraceParam();
	string m_sName;
	int m_iMode;
	int m_iMs;
	ref TraceParam m_Once;
	ref array<IEntity> m_aOwnExclude = {};

	void LCB_TraceVariant(string name, int mode)
	{
		m_sName = name;
		m_iMode = mode;
	}

	//! 0 LC: one param, ExcludeArray = the same array each call, 2 entities
	//! 1 one param, ExcludeArray set once at the start, 2 entities
	//! 2 one param, ExcludeArray = the same array each call, empty
	//! 3 one param, Exclude = one entity each call, no ExcludeArray
	//! 4 new param each call, ExcludeArray, 2 entities
	//! 5 one param, ExcludeArray = a new array each call, 2 entities
	bool Trace(notnull BaseWorld world, vector from, vector to, notnull array<IEntity> two)
	{
		TraceParam trace = m_Trace;
		if (m_iMode == 4)
			trace = new TraceParam();

		trace.Flags = TraceFlags.DEFAULT | TraceFlags.ANY_CONTACT;
		trace.LayerMask = EPhysicsLayerDefs.Projectile;
		if (m_iMode == 0 || m_iMode == 4)
		{
			m_aOwnExclude.Clear();
			m_aOwnExclude.Insert(two[0]);
			m_aOwnExclude.Insert(two[1]);
			trace.ExcludeArray = m_aOwnExclude;
		}
		else if (m_iMode == 1)
		{
			if (!m_Once)
			{
				m_aOwnExclude.Insert(two[0]);
				m_aOwnExclude.Insert(two[1]);
				m_Trace.ExcludeArray = m_aOwnExclude;
				m_Once = m_Trace;
			}
		}
		else if (m_iMode == 2)
		{
			m_aOwnExclude.Clear();
			trace.ExcludeArray = m_aOwnExclude;
		}
		else if (m_iMode == 3)
		{
			trace.Exclude = two[0];
		}
		else if (m_iMode == 5)
		{
			array<IEntity> fresh = {two[0], two[1]};
			trace.ExcludeArray = fresh;
		}

		trace.Start = from;
		trace.End = to;
		trace.TraceEnt = null;
		return world.TraceMove(trace, FilterCover) < 1;
	}
}

class LCB_TraceParamBench
{
	protected static const ResourceName CHARACTER = "{26A9756790131354}Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_Rifleman.et";
	protected static const int PAIRS = 500;
	protected static const int BLOCK = 5000;
	protected static const int BLOCKS = 8;

	//------------------------------------------------------------------------------------------------
	static void WaitForWorld()
	{
		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (!gameMode || !gameMode.IsRunning())
			return;

		GetGame().GetCallqueue().Remove(WaitForWorld);
		Run();
		GetGame().RequestClose();
	}

	//------------------------------------------------------------------------------------------------
	protected static vector RandomLand(notnull BaseWorld world, vector mins, vector maxs)
	{
		for (int attempt = 0; attempt < 50; attempt++)
		{
			float x = Math.RandomFloat(mins[0], maxs[0]);
			float z = Math.RandomFloat(mins[2], maxs[2]);
			float y = world.GetSurfaceY(x, z);
			if (y > 1)
				return Vector(x, y + 1.6, z);
		}

		return vector.Zero;
	}

	//------------------------------------------------------------------------------------------------
	protected static void Run()
	{
		Print("[LCB] traceparam start", LogLevel.NORMAL);
		BaseWorld world = GetGame().GetWorld();
		vector mins;
		vector maxs;
		world.GetBoundBox(mins, maxs);
		Math.Randomize(1234);

		array<vector> from = {};
		array<vector> to = {};
		for (int i = 0; i < PAIRS; i++)
		{
			vector a = RandomLand(world, mins, maxs);
			float angle = Math.RandomFloat(0, Math.PI2);
			float distance = Math.RandomFloat(5, 60);
			float x = a[0] + Math.Cos(angle) * distance;
			float z = a[2] + Math.Sin(angle) * distance;
			from.Insert(a);
			to.Insert(Vector(x, world.GetSurfaceY(x, z) + 1.6, z));
		}

		// Two real characters to exclude, standing away from the rays
		array<IEntity> two = {};
		Resource character = Resource.Load(CHARACTER);
		for (int i = 0; i < 2; i++)
		{
			EntitySpawnParams params = new EntitySpawnParams();
			params.TransformMode = ETransformMode.WORLD;
			params.Transform[3] = RandomLand(world, mins, maxs);
			IEntity spawned = GetGame().SpawnEntityPrefab(character, world, params);
			if (spawned)
				two.Insert(spawned);
		}

		if (two.Count() < 2)
		{
			Print("[LCB] traceparam aborted: no characters", LogLevel.ERROR);
			return;
		}

		array<ref LCB_TraceVariant> variants = {};
		variants.Insert(new LCB_TraceVariant("LC (reassign 2)", 0));
		variants.Insert(new LCB_TraceVariant("set once (2)", 1));
		variants.Insert(new LCB_TraceVariant("reassign empty", 2));
		variants.Insert(new LCB_TraceVariant("Exclude single", 3));
		variants.Insert(new LCB_TraceVariant("fresh param (2)", 4));
		variants.Insert(new LCB_TraceVariant("new array each (2)", 5));

		// Blocks taken in turn so warm-up and drift land on every variant alike
		int done;
		for (int b = 0; b < BLOCKS; b++)
		{
			string line = "[LCB] traceparam after " + (done + BLOCK).ToString() + " uses:";
			foreach (LCB_TraceVariant variant : variants)
			{
				int start = System.GetTickCount();
				for (int i = 0; i < BLOCK; i++)
				{
					int k = i % PAIRS;
					variant.Trace(world, from[k], to[k], two);
				}

				int ms = System.GetTickCount() - start;
				float us = ms * 1000.0 / BLOCK;
				line += " " + variant.m_sName + " " + us.ToString(-1, 1) + " us;";
			}

			done += BLOCK;
			PrintFormat("%1", line);
		}

		Print("[LCB] traceparam done", LogLevel.NORMAL);
	}
}
