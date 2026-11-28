--!strict

local battlefield = { 924045006 }

return {
	fields = battlefield,
	bossEntry = "hekaton",
	returnField = 241000200,
	returnPortal = 0,
	timeLimit = "field",
	showClock = true,
	reviveOnWarp = true,
	fieldScripts = false,
	strictPortals = true,
	exitPortalsReturn = true,
	noFamiliar = true,
	squad = {
		capacity = 13,
		registerSeconds = 300,
		minMembers = 1,
		lobbyField = 241000200,
	},
	lives = {
		fields = battlefield,
		pool = "perMember",
		count = 5,
		display = "deathCountInfo",
		respawn = "room",
	},
	encounter = {
		partHp = 100000000000,
		coreHp = 1000000000000,
		rewardPool = 130,
		rewardMaxPerMember = 30,
		rewardSharePercent = 1,
	},
	onStart = function(instance: Instance)
		if not instance:startEncounter() then
			instance:finish()
		end
	end,
}
