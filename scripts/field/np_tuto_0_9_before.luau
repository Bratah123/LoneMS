--!strict
-- Scene Change 3 (552000062): text6, then the Nautilus Bunkroom
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	return
end
tutorial.beginStill(user)
tutorial.screen(user, "text6")
user:delay(tutorial.screenMs.text6)
tutorial.moveOn(user, tutorial.field.nautilusBunkroom)
