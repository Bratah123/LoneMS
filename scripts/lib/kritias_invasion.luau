--!strict
-- Kritias Invasion: the private copy of the invaded region, its entry and the stones Blundell keeps
local kritiasInvasion = {}

kritiasInvasion.event = "kritias_invasion"

kritiasInvasion.field = {
	-- Public Northern Barracks, where Blundell 2230002 admits parties and pays the stones
	barracks = 241000200,
	-- Ranheim Academy of the invaded region, where a run starts
	academy = 241010110,
}

-- Every Map.wz 24101xxxx field: the towns, the barracks and the forests the run copies
kritiasInvasion.fields = {
	241010110,
	241010000,
	241010100,
	241010101,
	241010120,
	241010130,
	241010140,
	241010150,
	241010200,
	241010201,
	241010202,
	241010203,
	241010204,
	241010205,
	241010206,
	241010207,
	241010208,
	241010210,
	241010211,
	241010212,
	241010213,
	241010214,
	241010215,
	241010216,
	241010217,
	241010218,
	241010220,
	241010221,
	241010222,
	241010223,
	241010224,
	241010225,
	241010226,
	241010227,
	241010228,
}

-- Nov 21 and 22 2014 Ellinia rules: level 220, 30 minutes, ten lives, five seconds between potions
kritiasInvasion.rules = {
	levelMin = 220,
	memberMin = 2,
	memberMax = 6,
	timeLimit = 30 * 60,
	lives = 10,
	potionSeconds = 5,
	storyQuest = 32524,
}

kritiasInvasion.item = {
	antiMagicStone = 4009005,
}

-- The lifetime timed record the run's settlement adds to, in C++ constants::kKritiasPendingStonesRecord
kritiasInvasion.pendingRecord = "kritias.pending_stones"

local kLifetime: "lifetime" = "lifetime"
local kStoneSlotMax = 3000

function kritiasInvasion.pendingStones(user: User): number
	return user:timedRecord(kritiasInvasion.pendingRecord, kLifetime)
end

-- The most stones from count that fit the Etc tab, 0 when none do
function kritiasInvasion.fittingStones(user: User, count: number): number
	if count <= 0 then
		return 0
	end
	if user:canHold(kritiasInvasion.item.antiMagicStone, count) then
		return count
	end
	local fit = 0
	local step = kStoneSlotMax
	while step >= 1 do
		if fit + step <= count and user:canHold(kritiasInvasion.item.antiMagicStone, fit + step) then
			fit += step
		else
			step = math.floor(step / 2)
		end
	end
	return fit
end

-- Pays count of the pending stones in one step. False when the balance or the bag changed
function kritiasInvasion.claim(user: User, count: number): boolean
	local pending = kritiasInvasion.pendingStones(user)
	if count <= 0 or count > pending or not user:canHold(kritiasInvasion.item.antiMagicStone, count) then
		return false
	end
	if not user:setTimedRecord(kritiasInvasion.pendingRecord, kLifetime, pending - count) then
		return false
	end
	if not user:exchange({ [kritiasInvasion.item.antiMagicStone] = count }) then
		user:setTimedRecord(kritiasInvasion.pendingRecord, kLifetime, pending)
		return false
	end
	log(`[Kritias] Character {user.id} redeemed {count} stones, {pending - count} left`)
	return true
end

return kritiasInvasion
