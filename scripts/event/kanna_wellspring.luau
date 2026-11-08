--!strict
-- Spiritual Wellspring (807050300) for one Kanna of Shadow of Chaos (57445): q57149m spawns the Yokai Sage
local kannaJob = require("lib/kanna_advancement")

-- portal in01 of Goblin Forest 2, where q57149p stands
local goblinForestIn01 = 4

return {
	fields = { kannaJob.field.spiritualWellspring },
	returnField = kannaJob.field.goblinForest2,
	returnPortal = goblinForestIn01,
	timeLimit = 20 * 60,
}
