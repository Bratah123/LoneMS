--!strict
-- Hiver (1013204), Cave of Silence (914100023): Dangerous Premonition (22589) unmasks him
local story = require("lib/evan_story")

if not story.isStarted(user, story.quest.dangerousPremonition) then
	npc:sayOk("...")
	return
end
story.talk(npc, {
	"Oh? You came back. How unfortunate. I was hoping you'd be long gone by now.",
	{ me = "#p1013203#! What are you doing here? Why are there Black Wings all over the cave?" },
	"You've done everything we needed, Dragon Master. The magic that kept us away from this island is broken, thanks to you.",
	"So I have no more use for you. Men, take care of our little hero!",
})
user:quest(story.quest.hiversAmbush):setRecord("1")
npc:sayOk("#b(#p1013203# vanished into the dark. You have to get out of here and tell #p1013000# what happened!)#k", { playerSpeaks = true })
