--!strict
-- Afrien (1013205), Afrien's Memory (900030000): The Past, Onyx Dragons, Black Mage (22591)
local story = require("lib/evan_story")

if not story.isStarted(user, story.quest.thePast) then
	npc:sayOk("...")
	return
end
story.talk(npc, {
	"Freud... The Black Mage is too strong. If this goes on, every last one of us will be destroyed.",
	{ me = "(This must be #p1205000#'s memory... Who is Freud?)" },
	"His curse is meant for you, Freud. Then let it fall on me instead. You must live... and protect our child.",
	{ me = "(#p1205000# took the Black Mage's curse to save Freud... And their child... Could it be #p1013000#?)" },
})
user:quest(story.quest.afriensMemory):setRecord("1")
npc:sayOk("#b(The memory fades away. Leave through the portal and return to #p1205000#.)#k", { playerSpeaks = true })
