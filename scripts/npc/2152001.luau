--!strict
-- Elex (2152001), the Kindergarten Teacher in Edelstein: Request from a Kindergarten Teacher (23001)
local resistance = require("lib/resistance")

local sprout = 4000595
local quest = user:quest(resistance.quest.kindergartenTeacher)
if quest.state == resistance.kNotStarted and quest:canStart() then
	if resistance.offer(npc, quest, {
		"(The man gives a huge yawn and then suddenly notices you and scowls.)\r\nYou're #h #, right? I've heard about you. What do you want? Eh? The Headmaster sent you to help the townspeople? Yeah, I'll take you up on that offer. I have plenty of work.",
	}, `Shouldn't be too tough. I want to plant a garden here, to make the place more kid-friendly and the like. Grab me some #b#t{sprout}#s#k to plant in the garden. Got it?`, "Bah, you young'uns are so selfish. Think of the children!") then
		npc:sayOk(`Shouldn't be hard to find some #t{sprout}#s. Just exit left, hunt some #r#o150000#s#k, and grab the #t{sprout}#s they drop. Get me #b5#k. That should be enough to start a garden.`)
	end
	return
end
if quest.state == resistance.kStarted then
	if resistance.finish(npc, user, quest, { [sprout] = -5, [2000000] = 5, [2000003] = 5 }, {
		`You got the #t{sprout}#s, I see. Good. You know, Edelstein's gotten so dark and gloomy lately. This ought to lift the kids' spirits! Children deserve things like that.`,
	}, `You're helping the townspeople as a favor to the Headmaster, right? Then go talk to #b#p{resistance.npc.belleTown}##k in front of the #bPolice Station#k. She's a policewoman, but she jumps at the sight of her own shadow.`) then
		return
	end
	npc:sayOk(`You haven't collected all the #b#t{sprout}#s#k? Just head toward the #bpark to the left of town#k, hunt #r#o150000#s#k, and bring me #b5 of the #t{sprout}#s they drop#k.`)
	return
end
npc:sayOk("Kids these days... They need a place to play that's safe. A garden, maybe. Or a fence. A tall one.")
