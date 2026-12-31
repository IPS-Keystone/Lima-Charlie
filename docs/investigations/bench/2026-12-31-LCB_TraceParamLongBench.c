//------------------------------------------------------------------------------------------------
//! Local benchmark: a reused TraceParam against a fresh one per call, under something like a full server.
//! 30 riflemen and 4 vehicles in the densest town found, LC_Occlusion.Compute between random pairs of
//! them (both in the exclude list, as in LC), traces spread over frames for 6 minutes (12 in the first run), some characters
//! moved every few seconds. LC_Occlusion itself (a new param per trace since the fix) against the old reused one. One [LCB] line a minute. Never published. Armed by -lcBenchTraceParamLong.
modded class ArmaReforgerScripted
{
	override bool OnGameStart()
	{
		bool result = super.OnGameStart();
		if (System.IsCLIParam("lcBenchTraceParamLong") && RplSession.Mode() != RplMode.Client)
			GetCallqueue().CallLater(LCB_TraceParamLongBench.WaitForWorld, 1000, true);

		return result;
	}
}

//! LC_Occlusion as it was up to 2.0.8: one member TraceParam reused for every trace
class LCB_ReusedOcclusion : LC_Occlusion
{
	protected ref TraceParam m_Reused = new TraceParam();

	override protected bool TraceCover(notnull BaseWorld world, vector from, vector to, out IEntity cover)
	{
		cover = null;
		m_Reused.Flags = TraceFlags.DEFAULT | TraceFlags.ANY_CONTACT;
		m_Reused.LayerMask = EPhysicsLayerDefs.Projectile;
		m_Reused.ExcludeArray = m_aTraceExclude;
		m_Reused.Start = from;
		m_Reused.End = to;
		m_Reused.TraceEnt = null;
		m_iTraceCalls++;
		if (world.TraceMove(m_Reused, FilterCover) >= 1)
			return false;

		cover = m_Reused.TraceEnt;
		if (cover)
		{
			m_CoverEntity = cover;
			m_fCoverWidth = Width(cover);
		}
		else
		{
			m_bCoverIsWorld = true;
		}

		return true;
	}
}

class LCB_HouseQuery
{
	ref array<IEntity> m_aHouses = {};

	bool OnEntity(IEntity entity)
	{
		if (m_aHouses.Count() >= 400 || entity.GetParent())
			return true;

		string prefab = SCR_ResourceNameUtils.GetPrefabName(entity);
		if (prefab.Contains("Structures/Houses/") && !m_aHouses.Contains(entity))
			m_aHouses.Insert(entity);

		return true;
	}
}

class LCB_TraceParamLongBench
{
	protected static const ResourceName CHARACTER = "{26A9756790131354}Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_Rifleman.et";
	protected static const ResourceName VEHICLE_A = "{4A71F755A4513227}Prefabs/Vehicles/Wheeled/M998/M1025.et";
	protected static const ResourceName VEHICLE_B = "{259EE7B78C51B624}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469.et";
	protected static const int CHARACTERS = 30;
	protected static const int PAIRS_PER_FRAME = 12;
	protected static const int SETTLE_MS = 5000;
	protected static const int DURATION_MS = 6 * 60000;
	protected static const int REPORT_MS = 60000;
	protected static const int MOVE_MS = 3000;
	protected static const int MOVE_COUNT = 6;
	protected static const float SPREAD_M = 50;

	protected static ref array<IEntity> s_aCharacters = {};
	protected static ref LC_Occlusion s_Reused;
	protected static ref LC_Occlusion s_Fresh;
	protected static vector s_vCentre;
	protected static int s_iStartTick;
	protected static int s_iNextReportTick;
	protected static int s_iNextMoveTick;
	protected static int s_iFrames;
	protected static int s_iPairs;
	protected static int s_iBlocked;
	protected static int s_iReusedMs;
	protected static int s_iFreshMs;
	protected static int s_iReusedCallsAtReport;
	protected static int s_iFreshCallsAtReport;
	protected static int s_iMinute;

	//------------------------------------------------------------------------------------------------
	static void WaitForWorld()
	{
		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (!gameMode || !gameMode.IsRunning())
			return;

		GetGame().GetCallqueue().Remove(WaitForWorld);
		Setup();
	}

	//------------------------------------------------------------------------------------------------
	protected static void Setup()
	{
		Print("[LCB] traceparam long start", LogLevel.NORMAL);
		BaseWorld world = GetGame().GetWorld();
		LogTickResolution();
		Math.Randomize(4321);

		vector mins;
		vector maxs;
		world.GetBoundBox(mins, maxs);
		LCB_HouseQuery query = new LCB_HouseQuery();
		for (int i = 0; i < 60; i++)
		{
			float x = Math.RandomFloat(mins[0], maxs[0]);
			float z = Math.RandomFloat(mins[2], maxs[2]);
			world.QueryEntitiesBySphere(Vector(x, world.GetSurfaceY(x, z), z), 500, query.OnEntity, null, EQueryEntitiesFlags.STATIC);
		}

		// The house with the most others within 80 m stands for the middle of a town
		int best = -1;
		foreach (IEntity house : query.m_aHouses)
		{
			int near;
			foreach (IEntity other : query.m_aHouses)
			{
				if (vector.DistanceSqXZ(house.GetOrigin(), other.GetOrigin()) < 80 * 80)
					near++;
			}

			if (near > best)
			{
				best = near;
				s_vCentre = house.GetOrigin();
			}
		}

		PrintFormat("[LCB] houses found %1, town centre %2 with %3 houses within 80 m", query.m_aHouses.Count(), s_vCentre, best);

		Resource character = Resource.Load(CHARACTER);
		for (int i = 0; i < CHARACTERS; i++)
		{
			IEntity spawned = Spawn(world, character, RandomSpot(world));
			if (spawned)
				s_aCharacters.Insert(spawned);
		}

		Resource vehicleA = Resource.Load(VEHICLE_A);
		Resource vehicleB = Resource.Load(VEHICLE_B);
		int vehicles;
		for (int i = 0; i < 2; i++)
		{
			if (Spawn(world, vehicleA, RandomSpot(world)))
				vehicles++;

			if (Spawn(world, vehicleB, RandomSpot(world)))
				vehicles++;
		}

		PrintFormat("[LCB] spawned %1 characters, %2 vehicles", s_aCharacters.Count(), vehicles);
		if (s_aCharacters.Count() < 2)
		{
			Print("[LCB] traceparam long aborted: too few characters", LogLevel.ERROR);
			GetGame().RequestClose();
			return;
		}

		s_Reused = new LCB_ReusedOcclusion();
		s_Fresh = new LC_Occlusion();
		s_iStartTick = System.GetTickCount() + SETTLE_MS;
		s_iNextReportTick = s_iStartTick + REPORT_MS;
		s_iNextMoveTick = s_iStartTick;
		GetGame().GetCallqueue().CallLater(Frame, 0, true);
	}

	//------------------------------------------------------------------------------------------------
	//! The size of a GetTickCount step, which the summary's millisecond sums rely on being 1
	protected static void LogTickResolution()
	{
		int smallest = 1000000;
		int last = System.GetTickCount();
		int changes;
		int guard;
		while (changes < 20 && guard < 50000000)
		{
			guard++;
			int now = System.GetTickCount();
			if (now != last)
			{
				if (now - last < smallest)
					smallest = now - last;

				last = now;
				changes++;
			}
		}

		PrintFormat("[LCB] GetTickCount smallest step %1 ms over %2 steps", smallest, changes);
	}

	//------------------------------------------------------------------------------------------------
	protected static vector RandomSpot(notnull BaseWorld world)
	{
		float angle = Math.RandomFloat(0, Math.PI2);
		float distance = Math.RandomFloat(0, SPREAD_M);
		float x = s_vCentre[0] + Math.Cos(angle) * distance;
		float z = s_vCentre[2] + Math.Sin(angle) * distance;
		return Vector(x, world.GetSurfaceY(x, z), z);
	}

	//------------------------------------------------------------------------------------------------
	protected static IEntity Spawn(notnull BaseWorld world, Resource resource, vector position)
	{
		if (!resource || !resource.IsValid())
			return null;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform[3] = position;
		return GetGame().SpawnEntityPrefab(resource, world, params);
	}

	//------------------------------------------------------------------------------------------------
	protected static vector Ear(notnull IEntity entity)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(entity);
		if (character)
			return character.EyePosition();

		return entity.GetOrigin() + Vector(0, 1.6, 0);
	}

	//------------------------------------------------------------------------------------------------
	protected static void Frame()
	{
		int now = System.GetTickCount();
		if (now < s_iStartTick)
			return;

		BaseWorld world = GetGame().GetWorld();
		s_iFrames++;
		int count = s_aCharacters.Count();

		// Some people move about, so the scene the traces cross keeps changing
		if (now >= s_iNextMoveTick)
		{
			s_iNextMoveTick = now + MOVE_MS;
			for (int m = 0; m < MOVE_COUNT; m++)
			{
				IEntity mover = s_aCharacters[Math.RandomInt(0, count)];
				if (mover)
					mover.SetOrigin(RandomSpot(world));
			}
		}

		// The same pairs for both, the order swapped each frame so neither always goes first
		array<int> listeners = {};
		array<int> speakers = {};
		for (int p = 0; p < PAIRS_PER_FRAME; p++)
		{
			int a = Math.RandomInt(0, count);
			int b = Math.RandomInt(0, count - 1);
			if (b >= a)
				b++;

			listeners.Insert(a);
			speakers.Insert(b);
		}

		if (s_iFrames % 2 == 0)
		{
			s_iReusedMs += RunPairs(s_Reused, listeners, speakers, true);
			s_iFreshMs += RunPairs(s_Fresh, listeners, speakers, false);
		}
		else
		{
			s_iFreshMs += RunPairs(s_Fresh, listeners, speakers, false);
			s_iReusedMs += RunPairs(s_Reused, listeners, speakers, true);
		}

		if (now >= s_iNextReportTick)
			Report(now);
	}

	//------------------------------------------------------------------------------------------------
	//! Milliseconds the batch took, a whole-millisecond reading summed over many frames
	protected static int RunPairs(notnull LC_Occlusion occlusion, notnull array<int> listeners, notnull array<int> speakers, bool counted)
	{
		int start = System.GetTickCount();
		foreach (int p, int a : listeners)
		{
			IEntity listener = s_aCharacters[a];
			IEntity speaker = s_aCharacters[speakers[p]];
			if (!listener || !speaker)
				continue;

			float muffle = occlusion.Compute(listener, Ear(listener), speaker, Ear(speaker));
			if (counted)
			{
				s_iPairs++;
				if (muffle > 0)
					s_iBlocked++;
			}
		}

		return System.GetTickCount() - start;
	}

	//------------------------------------------------------------------------------------------------
	protected static void Report(int now)
	{
		s_iNextReportTick = now + REPORT_MS;
		s_iMinute++;
		int reusedCalls = s_Reused.GetTraceCalls();
		int freshCalls = s_Fresh.GetTraceCalls();
		int reusedNew = reusedCalls - s_iReusedCallsAtReport;
		int freshNew = freshCalls - s_iFreshCallsAtReport;
		s_iReusedCallsAtReport = reusedCalls;
		s_iFreshCallsAtReport = freshCalls;

		float reusedUs = 0;
		if (reusedNew > 0)
			reusedUs = s_iReusedMs * 1000.0 / reusedNew;

		float freshUs = 0;
		if (freshNew > 0)
			freshUs = s_iFreshMs * 1000.0 / freshNew;

		float blockedShare = 0;
		if (s_iPairs > 0)
			blockedShare = s_iBlocked * 100.0 / s_iPairs;

		float fps = s_iFrames / (REPORT_MS / 1000.0);
		PrintFormat("[LCB] long minute %1: old reused %2 us/TraceMove (%3 this minute, uses %4), LC now %5 us/TraceMove (%6), pairs %7, blocked %8 pct, frames/s %9",
			s_iMinute, reusedUs.ToString(-1, 2), reusedNew, reusedCalls, freshUs.ToString(-1, 2), freshNew, s_iPairs, blockedShare.ToString(-1, 1), fps.ToString(-1, 1));

		s_iReusedMs = 0;
		s_iFreshMs = 0;
		s_iPairs = 0;
		s_iBlocked = 0;
		s_iFrames = 0;

		if (now - s_iStartTick >= DURATION_MS)
		{
			GetGame().GetCallqueue().Remove(Frame);
			Print("[LCB] traceparam long done", LogLevel.NORMAL);
			GetGame().RequestClose();
		}
	}
}
