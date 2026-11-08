--!strict
-- Forecastle (915000000): a new Phantom's airship, the memory video and the walk to the Waist Deck
local direction = require("lib/direction")
local phantom = require("lib/phantom")

local me = phantom.me

type Step = { input: string, ms: number, effect: boolean? }

-- The restless pacing on the forecastle before the jump
local walk: { Step } = {
	{ input = "left", ms = 1000 },
	{ input = "none", ms = 1000 },
	{ input = "right", ms = 1000 },
	{ input = "none", ms = 1000 },
	{ input = "left", ms = 1000, effect = true },
	{ input = "none", ms = 1000 },
	{ input = "right", ms = 1000 },
	{ input = "none", ms = 1000 },
	{ input = "left", ms = 500 },
	{ input = "none", ms = 1000 },
}

if not phantom.isNewPhantom(user) then
	return
end
if phantom.isRecordDone(user, phantom.quest.introductionRecord) then
	user:warp(phantom.field.lumiere, phantom.portal.lumiereDeck)
end
phantom.enterSolo(user, field.id, phantom.event.tutorial)
if phantom.hasSeen(user, "airship") then
	user:warp(phantom.stageField(user))
end
user:wearNewEquip(phantom.item.tutorialCarte)
phantom.teachSkills(user, { phantom.skill.ghostwalk, phantom.skill.chumpChange })
direction.begin(user, { lock = false })
user:playVideo(phantom.video.memory)
user:screenEffect(phantom.effect.airship)
for _, step in walk do
	user:forcedInput(step.input)
	if step.effect then
		user:showAvatarOriented(phantom.tutorialAvatarEffect)
	end
	user:delay(step.ms)
end
direction.talk(user, {
	me("I believe it's time to make an appearance."),
	me("My heart is racing! It's been ages since I've felt so alive. Or anxious. I am terribly anxious."),
	me("If I stand here any longer, I'll lose the nerve. It's now or never!"),
})
direction.finish(user)
phantom.markSeen(user, "airship")
user:warp(phantom.field.waistDeck, phantom.portal.waistDeckIn)
