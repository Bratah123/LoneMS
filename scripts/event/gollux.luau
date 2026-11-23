--!strict

local combatRooms = {
	863010100,
	863010200, 863010210, 863010220, 863010230, 863010240,
	863010300, 863010310, 863010320, 863010330,
	863010400, 863010410, 863010420, 863010430,
	863010500, 863010600,
}
local rooms = table.clone(combatRooms)
table.insert(rooms, 863010700)

return {
	fields = rooms,
	bossEntry = "gollux",
	wholePartyAtEntry = 863010000,
	returnField = 863010000,
	returnPortal = 2,
	timeLimit = 30 * 60,
	showClock = false,
	reviveOnWarp = true,
	fieldScripts = false,
	strictPortals = true,
	exitPortalsReturn = true,
	lives = {
		fields = combatRooms,
		pool = "perMember",
		count = 5,
		display = "deathCountInfo",
		respawn = "room",
	},
	onStart = function(instance: Instance)
		if not instance:startEncounter() then
			instance:finish()
		end
	end,
}
