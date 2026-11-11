--!strict
-- Black Barrier Cave (552000074) of Tracking Down the Sender (53251): Baroq's henchmen and Burke for one Jett
local jett = require("lib/jett")

return {
	fields = { jett.field.barrierCave },
	-- 552000074's returnMap, where Eurek waits
	returnField = jett.field.leafre,
	-- Thirty minutes for six level 100 henchmen and the scene, then back to Leafre
	timeLimit = 30 * 60,
}
