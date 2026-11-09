--!strict
-- The Path of Bravery (20822) start, Kiku (1102100) in the Knight Orientation Area (130030100)
local tutorial = require("lib/cygnus_tutorial")

if not npc:askAccept("I don't know if they told you during the orientation, but we're here to fight the Black Mage. Right now, you're not fit to fight a black mop. I'm gonna fix that.\r\nYou ready for some action?") then
	npc:sayOk("Are you listening to me?")
	return
end
if quest.state == tutorial.kNotStarted and not quest:start() then
	return
end
npc:sayOk("Your first stop is #eKimu#n. If you get lost, hit the #e#bQ key#k#n and check your #e#rQuest Info#k#n. That's tip number one: always check your quest info before you go running your mouth!")
