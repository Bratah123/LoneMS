--!strict
-- Skill Starter (25829), start script, quest window: Eskalade's beginner skills, the missing ones taught
local angelicBuster = require("lib/angelic_buster")

local eskalade = angelicBuster.eskalade(npc)
local skill = angelicBuster.skill

local function named(skillId: number): string
	return `#s{skillId}# #b#q{skillId}##k`
end

eskalade:sayNext("Pay attention, my little pink pupil. Your dragon lord is about to explain your fabulous new tricks, and I only like to say things once. Maybe twice.")
eskalade:sayNext(`{named(skill.soulBuster)}\r\nThis is why you can swing my Soul Shooter and wear my Soul Ring at all. Without it, you'd just be a girl holding a very heavy cannon.`)
eskalade:sayNext(`{named(skill.grapplingHeart)}\r\nThrow a line of my magic at a platform above you and up you go. Very heroic. Very graceful. Try not to bonk your head.`)
eskalade:sayNext(`{named(skill.dayDreamer)}\r\nWhenever you need a break, this takes you to your very own room, #b#m{angelicBuster.field.lovelyBusterSuite}##k. The exit leads back to #b#m{angelicBuster.field.pantheon}##k.`)
eskalade:sayNext(`{named(skill.dressUp)}\r\nThe best part! Call on my power and transform into Angelic Buster. Your attack skills transform you on their own, too, so no hero ever catches you in your boring clothes.`)
eskalade:sayNext(`{named(skill.hyperCoordinate)}\r\nYou get to pick what you wear after the transformation. Open the Coordinate tab of your equipment window while you're transformed and make me proud.`)
for _, skillId in angelicBuster.creationSkills do
	if user:skillLevel(skillId) == 0 and not user:teachSkill(skillId, 1) then
		log(`[AngelicBuster] {user.name} could not learn skill {skillId} from quest {quest.id}`)
	end
end
if not angelicBuster.completeTalk(quest) then
	return
end
eskalade:sayOk("That's every skill you need to start. Check your skill window, then go out there and be adorable. I mean powerful. Both!")
