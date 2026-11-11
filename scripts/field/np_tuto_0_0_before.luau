--!strict
-- Scene Change 1 (552000060), the Jett start field: text0 and the shuttle, then Space Station Hectare 1
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	return
end
tutorial.beginStill(user)
tutorial.screen(user, "text0")
user:delay(tutorial.screenMs.text0)
tutorial.screen(user, "Shuttle/0")
user:delay(tutorial.screenMs.shuttle)
tutorial.moveOn(user, tutorial.field.hectare1)
