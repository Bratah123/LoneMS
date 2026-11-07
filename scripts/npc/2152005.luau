--!strict
-- Checky (2152005), the Mascot in Edelstein: Request from a Mascot (23005), whose flier goes on the board
local resistance = require("lib/resistance")

local flier = resistance.item.flier
local quest = user:quest(resistance.quest.mascot)
if quest.state == resistance.kNotStarted and quest:canStart() then
	if not user:canExchange({ [flier] = 1 }) then
		npc:sayOk("I'd ask you a favor, but make some room in your Etc inventory first.")
		return
	end
	if resistance.offer(npc, quest, {}, "Hey, #h #. What are you doing here? I'm busy handing out fliers. The Headmaster told you to help people? Really? Then could I ask you for a favor?", "I thought you were helping people. Were you lying? Hm... That's a shame.") then
		npc:sayOk("Okay, near the entrance to Edelstein's Free Market you can find a bulletin board. It's just over to the right a bit. I want you to #bpost the flier I just gave you on the bulletin board.#k It should be a cinch to find. The big, bold 'Click' is a total giveaway.")
	end
	return
end
if quest.state == resistance.kStarted then
	if resistance.finish(npc, user, quest, { [2000000] = 25, [2000003] = 25 }, {
		"Thanks for the help. I'd post them myself, but I'm...not permitted. THEY don't want us communicating freely, but they don't think of you, a kid, as a threat yet.",
		"Without free exchange of ideas, life in this town will become stagnant. We'll all become puppets. I can't let that happen!",
	}, "So, did you finish helping everyone, like the Headmaster suggested? Look around and double-check. If you've helped everyone, return to the #bHeadmaster#k and let him know.") then
		return
	end
	npc:sayOk("You haven't posted the flier yet. Please post it on the #bbulletin board in front of the Free Market#k.")
	return
end
npc:sayOk("Fliers! Get your fliers here! ...Nobody ever wants my fliers.")
