--!strict
-- In Search of Lost Memories (3540), start script, Chief Stan (1012003): Evan's Temple of Time memory
local story = require("lib/evan_story")
local templeOfTime = require("lib/temple_of_time")

story.talk(npc, {
	"Evan? #p1013103#'s second child? Look at you! I heard you've become a hero of Maple World!",
	"I still remember when you were just a farm boy, running errands with that strange lizard of yours...",
})
if quest.state == story.kNotStarted and not quest:start() then
	npc:sayOk("Let's talk about this later.")
	return
end
if quest.state == story.kStarted and not quest:complete() then
	npc:sayOk("Let's talk about this later.")
	return
end
templeOfTime.restoreMemory(user)
npc:sayOk("Ha! Life really is full of surprises. I'm proud of you, Evan. Go back to the #p2140001#, your memories are yours again.")
