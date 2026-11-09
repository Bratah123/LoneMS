--!strict
-- Well-Behaved Student (20825) start, Kinu (1102103) in the Forest of Beginnings (130030101): sit down for class
local tutorial = require("lib/cygnus_tutorial")

if not npc:askYesNo("I am Kinu. I will get you up to speed on Ereve's history. Now, go on and sit! I teach best when my students are shorter than me!") then
	npc:sayOk("Why are you still standing? That is not what a well-behaved student would do.")
	return
end
if quest.state == tutorial.kNotStarted and not quest:start() then
	return
end
tutorial.showGuide(user, tutorial.guide.sitDown)
npc:sayOk("Press #bX#k in front of any chair to sit down. If you own one, it's the same deal. X marks the butt.")
