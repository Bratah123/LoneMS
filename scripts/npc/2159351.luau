--!strict
-- Claudine (2159351), Secluded Corner in the Park (931050710): the Resistance's contact of 22613 and 22614
local story = require("lib/evan_story")

if story.isStarted(user, story.quest.sameEnemy) then
	npc:sayOk("The entrance on the #m310040210# leads into Gelimer's Laboratory. Bring me #b30 #t4033098#s#k from the Black Wings in there.")
	return
end
npc:sayOk("Keep your voice down. The Black Wings have ears all over #m310000000#.")
