//------------------------------------------------------------------------------------------------
//! Local soak test of Lima Charlie's whole client loop in Workbench play mode. Never published.
//! Armed by the file $profile:LCBench/soak.txt (Workbench takes no script CLI params here); with
//! $profile:LCBench/soak_old.txt as well, the writer gets the old reused-TraceParam occlusion for comparison.
//! 30 riflemen stand in for players around a listener character in the densest town: LC_Client.Tick runs
//! as usual (reader, radio links, writer with rooms, traces, JSON and the bridge file, HUD), with 6 of the
//! 30 "talking" at a time, changed every 5 s, and all of them jogging about. One [LCB] soak line a minute with LC's
//! own tick time and the frame rate, plus LC's own [LC] summary line (regular diagnostics forced on).
#ifdef WORKBENCH
modded class SCR_BaseGameMode
{
	override void EOnInit(IEntity owner)
	{
		super.EOnInit(owner);
		if (FileIO.FileExists(LCB_Soak.ARM_FILE))
			GetGame().GetCallqueue().CallLater(LCB_Soak.Wait, 2000, true);
	}
}
#endif

modded class LC_GameStateWriter
{
	override protected void CollectPlayerIds(notnull PlayerManager playerManager, notnull array<int> playerIds)
	{
		super.CollectPlayerIds(playerManager, playerIds);
		LCB_Soak.AddFakeIds(playerIds);
	}

	override protected IEntity GetPlayerEntity(notnull PlayerManager playerManager, int playerId)
	{
		IEntity fake = LCB_Soak.Fake(playerId);
		if (fake)
			return fake;

		return super.GetPlayerEntity(playerManager, playerId);
	}

	void LCB_UseReusedOcclusion()
	{
		m_Occlusion = new LCB_ReusedOcclusion();
	}
}

modded class LC_PluginStateReader
{
	override bool IsPlayerTalking(int playerId)
	{
		if (LCB_Soak.IsFakeId(playerId))
			return LCB_Soak.IsTalking(playerId);

		return super.IsPlayerTalking(playerId);
	}

	//! With no TeamSpeak plugin the writer drops to its 500 ms no-plugin rate; the soak wants the real rates
	override bool IsPluginRunning(int now)
	{
		if (LCB_Soak.Listener())
			return true;

		return super.IsPluginRunning(now);
	}

	override float GetVoiceRange(int playerId)
	{
		if (LCB_Soak.IsFakeId(playerId))
			return 20;

		return super.GetVoiceRange(playerId);
	}
}

modded class LC_Client
{
	override IEntity GetControlledEntity()
	{
		IEntity listener = LCB_Soak.Listener();
		if (listener)
			return listener;

		return super.GetControlledEntity();
	}

	override void GetListenerTransform(out vector position, out vector direction)
	{
		IEntity listener = LCB_Soak.Listener();
		if (!listener)
		{
			super.GetListenerTransform(position, direction);
			return;
		}

		ChimeraCharacter character = ChimeraCharacter.Cast(listener);
		if (character)
			position = character.EyePosition();
		else
			position = listener.GetOrigin();

		vector transform[4];
		listener.GetWorldTransform(transform);
		direction = transform[2];
	}

	override bool IsRegularDiagnostics()
	{
		if (LCB_Soak.Listener())
			return true;

		return super.IsRegularDiagnostics();
	}

	override protected void Tick()
	{
		int start = System.GetTickCount();
		super.Tick();
		LCB_Soak.AddTick(System.GetTickCount() - start);
	}

	void LCB_UseReusedOcclusion()
	{
		m_Writer.LCB_UseReusedOcclusion();
	}
}

class LCB_Soak
{
	static const string ARM_FILE = "$profile:LCBench/soak.txt";
	static const string OLD_FILE = "$profile:LCBench/soak_old.txt";
	protected static const ResourceName CHARACTER = "{26A9756790131354}Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_Rifleman.et";
	protected static const ResourceName VEHICLE_A = "{4A71F755A4513227}Prefabs/Vehicles/Wheeled/M998/M1025.et";
	protected static const ResourceName VEHICLE_B = "{259EE7B78C51B624}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469.et";
	protected static const int FAKE_BASE = 1000;
	protected static const int FAKES = 30;
	protected static const int TALKERS = 6;
	protected static const int TALK_CHANGE_MS = 5000;
	//! Every stand-in steps this far this often: 2.4 m/s, a jog (runs 1-2 moved 6 of them every 3 s)
	protected static const int MOVE_MS = 250;
	protected static const float STEP_M = 0.6;
	protected static const float SPREAD_M = 40;
	protected static const int SETTLE_MS = 5000;
	protected static const int REPORT_MS = 60000;
	protected static const int DURATION_MS = 6 * 60000;

	protected static IEntity s_Listener;
	protected static ref array<IEntity> s_aFakes = {};
	protected static ref set<int> s_Talking = new set<int>();
	protected static vector s_vCentre;
	protected static bool s_bActive;
	protected static int s_iStartTick;
	protected static int s_iNextReportTick;
	protected static int s_iNextMoveTick;
	protected static int s_iNextTalkTick;
	protected static int s_iLastFrameTick;
	protected static int s_iFrames;
	protected static int s_iWorstFrameMs;
	protected static int s_iTickMs;
	protected static int s_iTicks;
	protected static int s_iWorstTickMs;
	protected static int s_iMinute;

	//------------------------------------------------------------------------------------------------
	static IEntity Listener()
	{
		if (!s_bActive)
			return null;

		return s_Listener;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsFakeId(int playerId)
	{
		return s_bActive && playerId >= FAKE_BASE && playerId < FAKE_BASE + s_aFakes.Count();
	}

	//------------------------------------------------------------------------------------------------
	static IEntity Fake(int playerId)
	{
		if (!IsFakeId(playerId))
			return null;

		return s_aFakes[playerId - FAKE_BASE];
	}

	//------------------------------------------------------------------------------------------------
	static bool IsTalking(int playerId)
	{
		return s_Talking.Contains(playerId);
	}

	//------------------------------------------------------------------------------------------------
	static void AddFakeIds(notnull array<int> playerIds)
	{
		if (!s_bActive)
			return;

		foreach (int i, IEntity fake : s_aFakes)
		{
			playerIds.Insert(FAKE_BASE + i);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void AddTick(int ms)
	{
		if (!s_bActive)
			return;

		s_iTickMs += ms;
		s_iTicks++;
		if (ms > s_iWorstTickMs)
			s_iWorstTickMs = ms;
	}

	//------------------------------------------------------------------------------------------------
	static void Wait()
	{
		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (!gameMode || !gameMode.IsRunning())
			return;

		// A Game Master start controls no character, which is what starts LC_Client in the mod: start it here
		if (!LC_Client.Get())
		{
			SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
			if (!controller)
				return;

			LC_Client.Start(controller);
		}

		GetGame().GetCallqueue().Remove(Wait);
		Setup();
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
	protected static void Setup()
	{
		Print("[LCB] soak start", LogLevel.NORMAL);
		BaseWorld world = GetGame().GetWorld();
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

		Resource character = Resource.Load(CHARACTER);
		s_Listener = Spawn(world, character, RandomSpot(world));
		for (int i = 0; i < FAKES; i++)
		{
			IEntity fake = Spawn(world, character, RandomSpot(world));
			if (fake)
				s_aFakes.Insert(fake);
		}

		Resource vehicleA = Resource.Load(VEHICLE_A);
		Resource vehicleB = Resource.Load(VEHICLE_B);
		for (int i = 0; i < 2; i++)
		{
			Spawn(world, vehicleA, RandomSpot(world));
			Spawn(world, vehicleB, RandomSpot(world));
		}

		bool old = FileIO.FileExists(OLD_FILE);
		if (old)
			LC_Client.Get().LCB_UseReusedOcclusion();

		PrintFormat("[LCB] soak town %1 (%2 houses within 80 m), listener %3, %4 stand-in players, occlusion %5", s_vCentre, best, s_Listener != null, s_aFakes.Count(), old);
		if (!s_Listener || s_aFakes.Count() < 2)
		{
			Print("[LCB] soak aborted: spawn failed", LogLevel.ERROR);
			return;
		}

		s_bActive = true;
		int now = System.GetTickCount();
		s_iStartTick = now + SETTLE_MS;
		s_iNextReportTick = s_iStartTick + REPORT_MS;
		s_iNextMoveTick = s_iStartTick;
		s_iNextTalkTick = now;
		s_iLastFrameTick = now;
		GetGame().GetCallqueue().CallLater(Frame, 0, true);
	}

	//------------------------------------------------------------------------------------------------
	protected static void Frame()
	{
		int now = System.GetTickCount();
		BaseWorld world = GetGame().GetWorld();
		int count = s_aFakes.Count();

		if (now >= s_iNextTalkTick)
		{
			s_iNextTalkTick = now + TALK_CHANGE_MS;
			s_Talking.Clear();
			while (s_Talking.Count() < TALKERS && s_Talking.Count() < count)
			{
				s_Talking.Insert(FAKE_BASE + Math.RandomInt(0, count));
			}
		}

		if (now < s_iStartTick)
		{
			s_iLastFrameTick = now;
			s_iTickMs = 0;
			s_iTicks = 0;
			s_iWorstTickMs = 0;
			return;
		}

		int frameMs = now - s_iLastFrameTick;
		s_iLastFrameTick = now;
		s_iFrames++;
		if (frameMs > s_iWorstFrameMs)
			s_iWorstFrameMs = frameMs;

		if (now >= s_iNextMoveTick)
		{
			s_iNextMoveTick = now + MOVE_MS;
			// Everyone takes a step, as a crowd that keeps moving does: their walls come due again all the time
			foreach (IEntity walker : s_aFakes)
			{
				if (!walker)
					continue;

				float angle = Math.RandomFloat(0, Math.PI2);
				vector position = walker.GetOrigin();
				float x = position[0] + Math.Cos(angle) * STEP_M;
				float z = position[2] + Math.Sin(angle) * STEP_M;
				// Back towards the middle once they wander out of the town
				if (vector.DistanceSqXZ(Vector(x, 0, z), s_vCentre) > SPREAD_M * SPREAD_M)
				{
					x = position[0] + (s_vCentre[0] - position[0]) * 0.1;
					z = position[2] + (s_vCentre[2] - position[2]) * 0.1;
				}

				walker.SetOrigin(Vector(x, world.GetSurfaceY(x, z), z));
			}
		}

		if (now >= s_iNextReportTick)
			Report(now);
	}

	//------------------------------------------------------------------------------------------------
	protected static void Report(int now)
	{
		s_iNextReportTick = now + REPORT_MS;
		s_iMinute++;
		float seconds = REPORT_MS / 1000.0;
		float fps = s_iFrames / seconds;
		float tickMsPerSecond = s_iTickMs / seconds;
		float tickUs = 0;
		if (s_iTicks > 0)
			tickUs = s_iTickMs * 1000.0 / s_iTicks;

		PrintFormat("[LCB] soak minute %1: frames/s %2, worst frame %3 ms, LC tick %4 ms/s (%5 us each over %6 ticks), worst tick %7 ms",
			s_iMinute, fps.ToString(-1, 1), s_iWorstFrameMs, tickMsPerSecond.ToString(-1, 2), tickUs.ToString(-1, 1), s_iTicks, s_iWorstTickMs);

		s_iFrames = 0;
		s_iWorstFrameMs = 0;
		s_iTickMs = 0;
		s_iTicks = 0;
		s_iWorstTickMs = 0;

		if (now - s_iStartTick >= DURATION_MS)
		{
			GetGame().GetCallqueue().Remove(Frame);
			s_bActive = false;
			Print("[LCB] soak done", LogLevel.NORMAL);
		}
	}
}
