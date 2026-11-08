--!strict
-- Node 0 of Pantheon Clinic (940001240): Kylan, then quest 25720
local kaiser = require("lib/kaiser")
local story = require("lib/kaiser_story")

local kylan = kaiser.npc.kylan
local fenelle = kaiser.npc.fenelle

story.stop(user)
story.talk(user, {
	{ speaker = kylan, text = `Oh, you're awake! Don't get up too fast. #p{fenelle}# carried you here from the #b#m400010000##k herself.` },
	{ player = true, text = "The East Sanctum... The intruders! What happened to them?" },
	{ speaker = kylan, text = `They're gone. And there's more... #p{fenelle}# says you are the new #bKaiser#k.` },
	{ player = true, text = "Kaiser? Me?" },
	{ speaker = kylan, text = `That's all I know. #b#p{fenelle}##k is waiting for you in the #b#m{kaiser.field.pantheonTemple}##k. She'll explain everything.` },
	{ player = true, text = `This is awesome...I'm Kaiser! The ultimate warrior of Nova! I feel like I could punch a giant in the face! But...are my powers truly awesome? I should ask #p{fenelle}#.` },
})
story.finishTutorial(user)
