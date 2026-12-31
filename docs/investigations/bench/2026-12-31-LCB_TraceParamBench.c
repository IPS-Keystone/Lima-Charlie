//------------------------------------------------------------------------------------------------
//! Local benchmark: does a TraceParam reused for many TraceMove calls get slower than a fresh one per call?
//! Same settings as LC_Occlusion (DEFAULT | ANY_CONTACT, Projectile layer, ExcludeArray, FilterCover).
//! Never published. Armed by -lcBenchTraceParam on a dedicated server; logs [LCB] lines and quits.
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

//! LC_Occlusion's own member TraceParam and filter, opened up for timing
class LCB_TraceProbe : LC_Occlusion
{
	//! LC's pattern: the one member TraceParam, Start/End/TraceEnt reset each call
	bool Reused(notnull BaseWorld world, vector from, vector to, array<IEntity> exclude)
	{
		m_Trace.Flags = TraceFlags.DEFAULT | TraceFlags.ANY_CONTACT;
		m_Trace.LayerMask = EPhysicsLayerDefs.Projectile;
		m_Trace.ExcludeArray = exclude;
		m_Trace.Start = from;
		m_Trace.End = to;
		m_Trace.TraceEnt = null;
		return world.TraceMove(m_Trace, FilterCover) < 1;
	}

	//! The same member, but TraceEnt left as the last trace set it
	bool ReusedNoReset(notnull BaseWorld world, vector from, vector to, array<IEntity> exclude)
	{
		m_Trace.Flags = TraceFlags.DEFAULT | TraceFlags.ANY_CONTACT;
		m_Trace.LayerMask = EPhysicsLayerDefs.Projectile;
		m_Trace.ExcludeArray = exclude;
		m_Trace.Start = from;
		m_Trace.End = to;
		return world.TraceMove(m_Trace, FilterCover) < 1;
	}

	//! The proposed fix: a new TraceParam per call
	bool Fresh(notnull BaseWorld world, vector from, vector to, array<IEntity> exclude)
	{
		TraceParam trace = new TraceParam();
		trace.Flags = TraceFlags.DEFAULT | TraceFlags.ANY_CONTACT;
		trace.LayerMask = EPhysicsLayerDefs.Projectile;
		trace.ExcludeArray = exclude;
		trace.Start = from;
		trace.End = to;
		return world.TraceMove(trace, FilterCover) < 1;
	}
}

class LCB_TraceParamBench
{
	protected static const int PAIRS = 500;
	protected static const int BLOCK = 10000;
	protected static const int BLOCKS = 10;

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

		array<IEntity> exclude = {};
		LCB_TraceProbe reused = new LCB_TraceProbe();
		LCB_TraceProbe noReset = new LCB_TraceProbe();
		LCB_TraceProbe fresh = new LCB_TraceProbe();

		// Same answers from all three, as a sanity check
		int disagree;
		int blocked;
		for (int i = 0; i < PAIRS; i++)
		{
			bool r = reused.Reused(world, from[i], to[i], exclude);
			bool n = noReset.ReusedNoReset(world, from[i], to[i], exclude);
			bool f = fresh.Fresh(world, from[i], to[i], exclude);
			if (r)
				blocked++;

			if (r != f || n != f)
				disagree++;
		}

		PrintFormat("[LCB] traceparam pairs %1, blocked %2, disagreements %3", PAIRS, blocked, disagree);

		// Blocks interleaved so warm-up and drift land on every variant alike
		int done = PAIRS;
		for (int b = 0; b < BLOCKS; b++)
		{
			int start = System.GetTickCount();
			for (int i = 0; i < BLOCK; i++)
			{
				int k = i % PAIRS;
				reused.Reused(world, from[k], to[k], exclude);
			}

			int msReused = System.GetTickCount() - start;

			start = System.GetTickCount();
			for (int i = 0; i < BLOCK; i++)
			{
				int k = i % PAIRS;
				noReset.ReusedNoReset(world, from[k], to[k], exclude);
			}

			int msNoReset = System.GetTickCount() - start;

			start = System.GetTickCount();
			for (int i = 0; i < BLOCK; i++)
			{
				int k = i % PAIRS;
				fresh.Fresh(world, from[k], to[k], exclude);
			}

			int msFresh = System.GetTickCount() - start;
			done += BLOCK;
			float usReused = msReused * 1000.0 / BLOCK;
			float usNoReset = msNoReset * 1000.0 / BLOCK;
			float usFresh = msFresh * 1000.0 / BLOCK;
			PrintFormat("[LCB] traceparam after %1 traces per object: reused %2 us, reused no reset %3 us, fresh %4 us", done, usReused, usNoReset, usFresh);
		}

		Print("[LCB] traceparam done", LogLevel.NORMAL);
	}
}
