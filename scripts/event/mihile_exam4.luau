--!strict
-- Ereve Garden (913070100) for one Mihile on Ensorcelled Knights (20411): 100 Ensorcelled Knights
local advancement = require("lib/mihile_advancement")
local mihile = require("lib/mihile")

return {
	fields = { advancement.field.ereveGarden },
	returnField = mihile.field.ereve,
	timeLimit = mihile.examSeconds,
	showClock = true,
}
