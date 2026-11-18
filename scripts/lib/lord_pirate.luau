--!strict
-- Guon's Lord Pirate party quest (PQuest.img 1204): the fields, items, stage rules and lines its scripts share
local lordPirate = {}

lordPirate.event = "lord_pirate"

lordPirate.field = {
	guestHouse = 910002000,
	step1 = 925100000,
	step2 = 925100100,
	step3 = 925100400,
	step4 = 925100500,
	reward = 925100600,
	exit = 925100700,
}

lordPirate.item = {
	oldMetalKey = 4001117,
	wuYangSummon = 4001123,
	hatFragment = 4001455,
	chestKey = 4031437,
}

-- Step 1: the boxes 2511000 and the ambush each one hides
lordPirate.box = {
	template = 2511000,
	ambush = {
		{ mob = 9300109, count = 3 },
		{ mob = 9300110, count = 5 },
	},
}

type MarkPhase = { mob: number, mark: number, name: string, medal: string }

-- Step 2: each phase refills only its mob, which drops its mark
lordPirate.markPhases = {
	{ mob = 9300114, mark = 4001120, name = "Mark of the Rookie Pirate", medal = "Rookie" },
	{ mob = 9300115, mark = 4001121, name = "Mark of the Rising Pirate", medal = "Rising" },
	{ mob = 9300116, mark = 4001122, name = "Mark of the Veteran Pirate", medal = "Veteran" },
} :: { MarkPhase }
lordPirate.marksPerPhase = 10

-- Step 3: the four doors 2519000-2519003 and the spawn box each one closes
lordPirate.doors = { "sMob1", "sMob2", "sMob3", "sMob4" }
lordPirate.doorReach = { x = 160, y = 75 }

-- Step 4: the boss by chests opened, on the floor under the [H] spot (777, 140)
lordPirate.bosses = { [0] = 9300119, [1] = 9300105, [2] = 9300106 }
lordPirate.bossSpawn = { x = 777, y = 238 }
lordPirate.wuYang = 2094001
lordPirate.wuYangSpawn = { x = 777, y = 238 }
-- Reactor 2516000 in 925100500, the type 100 event that takes 4001123
lordPirate.wuYangReactor = { template = 2516000, x = 411, y = 238 }
-- Longer than the reactor's 1 s find-item delay, in case the drop is refused
lordPirate.wuYangFallbackSeconds = 3
-- The wrap-up clock of a cleared step 4, so a slow talk never fails the run
lordPirate.clearedBossSeconds = 60

-- The chest 2512001: its loot, dropped where it stands
lordPirate.chest = {
	template = 2512001,
	fragments = 5,
	potions = { 2000005, 2001001, 2000004 },
	potionCount = 3,
	mesoMin = 10000,
	mesoMax = 20000,
	spread = 25,
}

-- Wu Yang's reward: percent of next-level EXP by chests opened, and fragments by kills
lordPirate.finalExpPercent = { [0] = 5, [1] = 8, [2] = 10 }
lordPirate.killsPerFragment = 3
lordPirate.maxFragments = 30

type HatStep = { hat: number, name: string, from: number?, fromName: string?, fragments: number }

-- Guon's hat exchange: each hat takes the one below it and more fragments
lordPirate.hats = {
	{ hat = 1002573, name = "Average Lord Pirate Hat", fragments = 30 },
	{ hat = 1002574, name = "Acceptable Lord Pirate Hat", from = 1002573, fromName = "Average Lord Pirate Hat", fragments = 60 },
	{ hat = 1003267, name = "Fashionable Lord Pirate Hat", from = 1002574, fromName = "Acceptable Lord Pirate Hat", fragments = 90 },
} :: { HatStep }

-- The line each member reads on entering a stage's field
lordPirate.stageNotice = {
	[925100000] = "Defeat the pirates guarding the way! The boxes hide more of them.",
	[925100100] = "Bring Guon 10 Rookie, 10 Rising and 10 Veteran Pirate marks.",
	[925100400] = "Seal the four doors with Old Metal Keys and clear the deck!",
	[925100500] = "Lord Pirate is here. Free Wu Yang!",
	[925100600] = "Talk to Wu Yang before the ship leaves.",
}

-- The boss by chests opened: none, one, two or more
function lordPirate.bossFor(chests: number): number
	return lordPirate.bosses[math.clamp(chests, 0, 2)]
end

function lordPirate.isBoss(templateId: number): boolean
	for _, boss in lordPirate.bosses do
		if boss == templateId then
			return true
		end
	end
	return false
end

return lordPirate
