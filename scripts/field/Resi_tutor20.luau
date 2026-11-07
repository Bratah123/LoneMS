--!strict
-- Neglected Rocky Mountain (931000001), the hide-and-seek: the guide until the first friend is found
local resistance = require("lib/resistance")

if resistance.inTutorial(user) and resistance.hidersFound(user) == 0 then
	user:screenEffect("Map/Effect.img/resistance/tutorialGuide")
end
