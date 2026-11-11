--!strict
-- Space Station Hectare 2 (552000020) enter: the airship takes off, Covering the Screen (53246) done
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	return
end
if not tutorial.isCompleted(user, tutorial.quest.coveringTheScreen) then
	user:speaker(tutorial.npc.burke):sayOk("Things are finally comin' up Burke. You just sit tight and things can go back to the way they used to be...")
	tutorial.ensureStarted(user, tutorial.quest.coveringTheScreen)
	user:quest(tutorial.quest.coveringTheScreen):forceComplete()
end
user:warp(tutorial.field.sceneChange2)
