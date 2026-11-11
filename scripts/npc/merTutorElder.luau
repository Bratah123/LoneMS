require("lib/mercedes_tutorial").elders(user)
local quest = user:quest(24002)
if quest.state == 1 and quest:canComplete(npc.id) then
    require("lib/mercedes_tutorial").philius(npc, user, quest)
else
    require("lib/mercedes").talkQuest(npc, user, { 24002 })
end
