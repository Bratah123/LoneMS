--!strict
-- Space Station Hectare 1 (552000010) for one new Jett: Burke's guards in a copy of the user's own
local tutorial = require("lib/jett_tutorial")

return {
	fields = { tutorial.field.hectare1 },
	-- 552000010's returnMap, where a relog replays the shuttle scene
	returnField = tutorial.field.sceneChange1,
}
