--!strict
-- Scene Change 2 (552000061): the shuttle falls through time and the white light, then Wrecked Airship 1
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	return
end
tutorial.beginStill(user)
tutorial.screen(user, "TimeTravel/0")
user:delay(tutorial.screenMs.timeTravel)
tutorial.screen(user, "whiteOut")
user:delay(tutorial.screenMs.whiteOut)
tutorial.moveOn(user, tutorial.field.wreckedAirship1)
