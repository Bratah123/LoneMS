--!strict
-- Lady of Mystery (2159350), past Hiver's trap (931050701): Claudine, masked, takes Evan for a Black Wing (22611)
local story = require("lib/evan_story")

local record = user:quest(story.quest.mineTrap)
if not story.isStarted(user, story.quest.intoTheMine) or record.record == "1" then
	npc:sayOk("Hmph...")
	return
end
story.talk(npc, {
	"...What is a human doing in a place like this...?! Are you one of the Black Wings?!",
	{ me = "Huh? Who are you? Where is #p1013203#?!" },
	"(Not a Black Wing? Then who...?)",
	"Answer me. Who are you?",
	{ me = "I'm a Dragon Master... I came here because I heard #p1013203# would be here..." },
})
record:setRecord("1")
npc:sayOk("(Not a Black Wing, just an ordinary person? Forget it. I have to go!)")
