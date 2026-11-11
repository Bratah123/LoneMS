--!strict
-- Space Station Hectare 2 (552000020): the run past the covered screens to the enter portal
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	return
end
if tutorial.isCompleted(user, tutorial.quest.coveringTheScreen) then
	user:warp(tutorial.field.sceneChange2)
end
tutorial.applyForcedStats(user)
tutorial.ensureStarted(user, tutorial.quest.coveringTheScreen)
user:message("The screens are dark. Run to the vault at the far end of the station!", "notice")
