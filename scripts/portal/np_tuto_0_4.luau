--!strict
-- Space Station Hectare 2 (552000020) enter: the core, Burke's betrayal, Covering the Screen (53246) done
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	return
end
local burke = user:speaker(tutorial.npc.burke)
local me = { playerSpeaks = true }
if not tutorial.isCompleted(user, tutorial.quest.coveringTheScreen) then
	burke:sayNext("Burke, I've got the core! Get the shuttle ready, we're leaving!", me)
	burke:sayNext("Sorry, partner. This is where we part ways. The core leaves with me, and you... you don't leave at all.")
	burke:sayOk("Burke?! You set me up!", me)
	tutorial.ensureStarted(user, tutorial.quest.coveringTheScreen)
	user:quest(tutorial.quest.coveringTheScreen):forceComplete()
end
user:warp(tutorial.field.sceneChange2)
