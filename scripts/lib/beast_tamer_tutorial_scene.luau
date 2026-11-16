--!strict
-- The Beast Tamer tutorial's scene fields and the portals that lead into them
local beastTamer = require("lib/beast_tamer")
local skip = require("lib/beast_tamer_tutorial_skip")
local tutorial = require("lib/beast_tamer_tutorial")

local scene = {}

local field = tutorial.field
local npc = tutorial.npc
local home = tutorial.home
local goHome = tutorial.goHome
local travel = tutorial.travel
local narrate = tutorial.narrate
local cast = tutorial.cast
local by = tutorial.by
local mine = tutorial.mine

-- Each scene field: the step it leads to and the field it warps to after playing
type SceneRule = { target: number?, nextField: number, play: (User) -> () }

local scenes: { [number]: SceneRule } = {
	[field.intro] = {
		target = field.village,
		nextField = field.village,
		play = function(user: User)
			narrate(user, {
				"Deep in the forest of Arboren lies a little village called Stump Town.",
				"Its kids grow up on stories of the Heroes who saved Maple World.",
				"And one of them is SURE they're going to be the next big hero.",
			})
		end,
	},
	[field.catScene] = {
		target = field.bellWoods,
		nextField = field.bellWoods,
		play = function(user: User)
			cast(user, {
				mine("Ha! That trap didn't stand a chance against me!"),
				by(npc.arby, "Meow... Thanks, kid. But I've got a bigger problem now."),
			})
		end,
	},
	[field.wolfScene] = {
		target = field.wolfWoods,
		nextField = field.wolfWoods,
		play = function(user: User)
			narrate(user, {
				"Howls echo between the trees...",
				"Wolves! A whole pack of them is closing in on you and the cat.",
			})
		end,
	},
	[field.returnScene] = {
		target = field.laiTown,
		nextField = field.laiTown,
		play = function(user: User)
			narrate(user, {
				"You run all the way back to Stump Town, ready to brag to Bran...",
				"...but the town is in an uproar. What happened while you were gone?",
			})
		end,
	},
	[field.invasionScene] = {
		target = field.powahTown,
		nextField = field.powahTown,
		play = function(user: User)
			cast(user, {
				by(npc.hilga, "They're back! More kobolds are coming out of the woods!"),
				mine("Don't worry, Ms. Hilga. Lai and I will handle it!"),
			})
		end,
	},
	[field.fortScene] = {
		target = field.fortTown,
		nextField = field.fortTown,
		play = function(user: User)
			cast(user, {
				by(npc.lai, "Hold on. Someone big wants to meet you."),
				by(npc.fort, "So you're the kid everyone's talking about. Name's Fort. Let's see what you've got."),
			})
		end,
	},
	[field.fleeScene] = {
		target = field.koboldTown,
		nextField = field.koboldTown,
		play = function(user: User)
			narrate(user, {
				"The kobolds are pouring into town from every side!",
				"Fort and Lai lead the villagers up into the big tree. Time to fight!",
			})
		end,
	},
	[field.treeScene] = {
		target = field.treeCourse,
		nextField = field.treeCourse,
		play = function(user: User)
			cast(user, {
				by(npc.lai, "Everyone made it up the tree. The kobolds can't climb this high."),
				by(npc.fort, "Good. Now let's see you leap like a real hero, kid."),
			})
		end,
	},
	[field.sleepScene] = {
		target = field.gathering,
		nextField = field.raidScene,
		play = function(user: User)
			narrate(user, {
				"Worn out from the fight, you fall asleep in the branches...",
				"...and you sleep for three whole days.",
			})
		end,
	},
	[field.raidScene] = {
		target = field.gathering,
		nextField = field.ekaScene,
		play = function(user: User)
			cast(user, {
				by(npc.bran, "Help! The kobolds came back, and their boss is with them!"),
				mine("Not again! Hang on, Bran!"),
			})
		end,
	},
	[field.ekaScene] = {
		target = field.gathering,
		nextField = field.gathering,
		play = function(user: User)
			cast(user, {
				by(npc.eka, "SCREEEEE! Out of my forest, you smelly little pests!"),
				mine("Whoa... They're frozen stiff. Who are YOU?"),
				by(npc.eka, "Eka. Arby says you're the new Critter Champ. Don't make me regret helping."),
			})
		end,
	},
	[field.farewellWalk] = {
		target = field.outskirtsCritters,
		nextField = field.outskirtsCritters,
		play = function(user: User)
			cast(user, {
				by(npc.bran, "Okay, okay... Maybe you really ARE hero material."),
				mine("Told you! See you later, Stump Town!"),
			})
		end,
	},
	[field.departure] = {
		target = nil,
		nextField = beastTamer.field.stumpTown,
		play = function(user: User)
			narrate(user, {
				"With Lai, Fort, Eka and Arby at your side, you leave home behind.",
				"Next stop: Stump Town, and the start of a real hero's journey!",
			})
		end,
	},
}

-- onUserEnter of a scene field: plays when the step it leads to is next
function scene.play(user: User, fieldId: number)
	local rule = scenes[fieldId]
	if rule == nil or not beastTamer.isBeastTamer(user) then
		return
	end
	skip.toHenesys(user)
	if home(user) ~= rule.target then
		goHome(user)
	end
	if fieldId == field.departure and user:questState(beastTamer.quest.toStumpTown) == beastTamer.kNotStarted then
		user:quest(beastTamer.quest.toStumpTown):start()
	end
	rule.play(user)
	travel(user, rule.nextField)
end

-- Portal scripts: the way out opens once the field's step is done
function scene.leave(user: User, fieldId: number, hint: string)
	if not beastTamer.isBeastTamer(user) then
		return
	end
	local target = scenes[fieldId] ~= nil and scenes[fieldId].nextField or nil
	if target ~= nil then
		tutorial.enter(user, target)
	end
	local exit = tutorial.stepExit(user, fieldId)
	if exit ~= nil then
		tutorial.enter(user, exit)
	end
	tutorial.enterCopy(user)
	user:message(hint)
end

return scene
