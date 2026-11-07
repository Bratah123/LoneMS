--!strict
-- Brighton (2152002), the Streetsweeper in Edelstein: Request from a Streetsweeper (23004)
local resistance = require("lib/resistance")

local cork = 4000597
local quest = user:quest(resistance.quest.streetsweeper)
if quest.state == resistance.kNotStarted and quest:canStart() then
	if resistance.offer(npc, quest, {
		"(A man with a broom appears to be humming happily to himself.)\r\nAh, #h #! Isn't it beautiful today? What brings you here? Shouldn't you be out playing? Hm? The Headmaster asked you to help the townspeople?\r\n(He gives you a knowing smile and a wink.)",
	}, "Then I'll gladly accept your offer to help! Downtown Edelstein is sparkling clean because I sweep every day, but that's not the case for the outskirts of town. Would you be so kind as to clean the outskirts for me?", "Ah, do you loathe chores and cleaning? A lot of people feel that way. But let me tell you, seeing the difference you make feels INCREDIBLE! Think about it, hm?") then
		npc:sayOk(`Okay! Take the portal to the left and head to #b#m310020200##k. Once there, eliminate the #r#o150002#s#k and bring me the #b#t{cork}#s#k that they toss all over the place. I think #b5#k should be enough to clean the streets. Thanks!`)
	end
	return
end
if quest.state == resistance.kStarted then
	if resistance.finish(npc, user, quest, { [cork] = -5, [2000000] = 20, [2000003] = 20 }, {
		"You picked up the trash! I'm sure the outskirts simply sparkle now! I wish I could've done it myself, but circumstances being what they are...",
	}, `Anyway, you said you were going around town helping others, right? Have you talked to #b#p{resistance.npc.checkyTown}#, the guy in the bear suit#k handing out fliers? #p{resistance.npc.checkyTown}# needed help with something. Why don't you go over there and talk to him?`) then
		return
	end
	npc:sayOk(`You haven't collected the trash. Head to your #bleft#k, eliminate the #r#o150002#s#k, and bring me #b5 #t{cork}#s#k, okay?`)
	return
end
npc:sayOk("(Brighton hums as he sweeps.) A clean street is a happy street!")
