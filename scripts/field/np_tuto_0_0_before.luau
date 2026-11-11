--!strict
-- Scene Change 1 (552000060), the Jett start field: the news of the king and the title, then Hectare 1
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	return
end
tutorial.beginStill(user)
tutorial.screen(user, "text0")
user:delay(tutorial.screenMs.text0)
tutorial.moveOn(user, tutorial.field.hectare1)
