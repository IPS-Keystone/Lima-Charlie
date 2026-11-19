//------------------------------------------------------------------------------------------------
//! Local benchmark of Lima Charlie's radio terrain trace (LC_Terrain.Hills, LC_RadioLinks.Update). Never
//! published. Armed by -lcBenchTerrain on a dedicated server; logs [LCB] lines and quits.
modded class ArmaReforgerScripted
{
	override bool OnGameStart()
	{
		bool result = super.OnGameStart();
		if (System.IsCLIParam("lcBenchTerrain") && RplSession.Mode() != RplMode.Client)
			GetCallqueue().CallLater(LCB_TerrainBench.WaitForWorld, 1000, true);

		return result;
	}
}

class LCB_TerrainBench
{
	protected static const int PAIRS = 1000;
	protected static const int SURFACE_CALLS = 200000;
	protected static const int UPDATE_CALLS = 400;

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
	protected static void Run()
	{
		Print("[LCB] terrain start", LogLevel.NORMAL);
		BaseWorld world = GetGame().GetWorld();
		vector mins;
		vector maxs;
		world.GetBoundBox(mins, maxs);
		PrintFormat("[LCB] world bounds %1 .. %2", mins, maxs);

		BenchSurface(world, mins, maxs);
		array<float> lengths = {500, 2000, 3200, 6000, 10000};
		foreach (float length : lengths)
		{
			BenchHills(world, mins, maxs, length);
		}

		BenchUpdate(world, mins, maxs, 1, 3000);
		BenchUpdate(world, mins, maxs, 5, 3000);
		BenchUpdate(world, mins, maxs, 5, 8000);
		Print("[LCB] terrain done", LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	protected static vector RandomLand(notnull BaseWorld world, vector mins, vector maxs, float margin)
	{
		for (int attempt = 0; attempt < 100; attempt++)
		{
			float x = Math.RandomFloat(mins[0] + margin, maxs[0] - margin);
			float z = Math.RandomFloat(mins[2] + margin, maxs[2] - margin);
			float y = world.GetSurfaceY(x, z);
			if (y > 1)
				return Vector(x, y + 1.6, z);
		}

		return vector.Zero;
	}

	//------------------------------------------------------------------------------------------------
	//! A point `distance` away on land in a random direction, staying on the map; the start itself if none found
	protected static vector Away(notnull BaseWorld world, vector mins, vector maxs, vector from, float distance)
	{
		for (int attempt = 0; attempt < 100; attempt++)
		{
			float angle = Math.RandomFloat(0, Math.PI2);
			float x = from[0] + Math.Cos(angle) * distance;
			float z = from[2] + Math.Sin(angle) * distance;
			if (x < mins[0] || x > maxs[0] || z < mins[2] || z > maxs[2])
				continue;

			float y = world.GetSurfaceY(x, z);
			if (y > 1)
				return Vector(x, y + 1.6, z);
		}

		return from;
	}

	//------------------------------------------------------------------------------------------------
	protected static void BenchSurface(notnull BaseWorld world, vector mins, vector maxs)
	{
		float sum;
		int start = System.GetTickCount();
		for (int i = 0; i < SURFACE_CALLS; i++)
		{
			sum += world.GetSurfaceY(Math.RandomFloat(mins[0], maxs[0]), Math.RandomFloat(mins[2], maxs[2]));
		}

		int ms = System.GetTickCount() - start;

		// The same loop without the lookup, to take out the random numbers and loop
		start = System.GetTickCount();
		for (int i = 0; i < SURFACE_CALLS; i++)
		{
			sum += Math.RandomFloat(mins[0], maxs[0]) + Math.RandomFloat(mins[2], maxs[2]);
		}

		int baseMs = System.GetTickCount() - start;
		float per = (ms - baseMs) * 1000.0 / SURFACE_CALLS;
		PrintFormat("[LCB] GetSurfaceY: %1 calls in %2 ms (loop alone %3 ms) = %4 us per lookup (%5)", SURFACE_CALLS, ms, baseMs, per, sum > 0);
	}

	//------------------------------------------------------------------------------------------------
	protected static void BenchHills(notnull BaseWorld world, vector mins, vector maxs, float length)
	{
		array<vector> from = {};
		array<vector> to = {};
		for (int i = 0; i < PAIRS; i++)
		{
			vector a = RandomLand(world, mins, maxs, 0);
			vector b = Away(world, mins, maxs, a, length);
			if (b == a)
				continue;

			from.Insert(a);
			to.Insert(b);
		}

		if (from.IsEmpty())
		{
			PrintFormat("[LCB] hills %1 m: no pairs fit the map", length);
			return;
		}

		array<float> hills = {};
		int blocked;
		int hillTotal;
		int start = System.GetTickCount();
		for (int i = 0; i < from.Count(); i++)
		{
			if (LC_Terrain.Hills(from[i], to[i], hills) > 0)
			{
				blocked++;
				hillTotal += hills.Count();
			}
		}

		int ms = System.GetTickCount() - start;
		float per = ms * 1000.0 / from.Count();
		float hillsPer = 0;
		if (blocked > 0)
			hillsPer = hillTotal / (float)blocked;

		PrintFormat("[LCB] hills %1 m: %2 links in %3 ms = %4 us per link; blocked %5, %6 hills per blocked link", length, from.Count(), ms, per, blocked, hillsPer);
	}

	//------------------------------------------------------------------------------------------------
	//! LC_RadioLinks.Update as the client calls it, `links` transmitters at `length`: once with the listener
	//! still (cached), once with the listener flying at 70 m/s
	protected static void BenchUpdate(notnull BaseWorld world, vector mins, vector maxs, int links, float length)
	{
		vector listener = RandomLand(world, mins, maxs, 600);
		map<int, vector> requests = new map<int, vector>();
		for (int i = 0; i < links; i++)
		{
			vector far = Away(world, mins, maxs, listener, length);
			if (far == listener)
			{
				PrintFormat("[LCB] links update %1 x %2 m: does not fit the map", links, length);
				return;
			}

			requests.Set(100 + i, far);
		}

		LC_RadioLinks still = new LC_RadioLinks();
		int now = 1000;
		int start = System.GetTickCount();
		for (int i = 0; i < UPDATE_CALLS; i++)
		{
			still.Update(now, requests, listener);
			now += 50;
		}

		int stillMs = System.GetTickCount() - start;

		LC_RadioLinks moving = new LC_RadioLinks();
		now = 1000;
		// 70 m/s in a straight line (an aircraft): 3.5 m each 50 ms call, 1.4 km over the run
		vector step = Vector(3.5, 0, 0);
		vector position = listener;
		start = System.GetTickCount();
		for (int i = 0; i < UPDATE_CALLS; i++)
		{
			position = position + step;
			moving.Update(now, requests, position);
			now += 50;
		}

		int movingMs = System.GetTickCount() - start;

		int jsonStart = System.GetTickCount();
		string json;
		for (int i = 0; i < UPDATE_CALLS; i++)
		{
			json = moving.BuildJson();
		}

		int jsonMs = System.GetTickCount() - jsonStart;
		PrintFormat("[LCB] links update %1 x %2 m, %3 calls at 50 ms: listener still %4 ms (%5 us a call), flying 70 m/s %6 ms (%7 us a call); BuildJson %8 us (%9 bytes)", links, length, UPDATE_CALLS, stillMs, stillMs * 1000.0 / UPDATE_CALLS, movingMs, movingMs * 1000.0 / UPDATE_CALLS, jsonMs * 1000.0 / UPDATE_CALLS, json.Length());
	}
}
