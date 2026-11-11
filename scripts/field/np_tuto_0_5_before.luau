--!strict
-- Scene Change 2 (552000061): the airship is shot down and falls through time, then Wrecked Airship 1
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	return
end
tutorial.beginStill(user)
tutorial.screen(user, "Shuttle/0")
user:delay(tutorial.screenMs.shuttle)
tutorial.screen(user, "TimeTravel/0")
user:delay(tutorial.screenMs.timeTravel)
tutorial.screen(user, "text1")
user:delay(tutorial.screenMs.text1)
tutorial.moveOn(user, tutorial.field.wreckedAirship1)
