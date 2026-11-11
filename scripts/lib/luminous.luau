--!strict
local luminous = {}

luminous.job = { beginner = 2004, first = 2700, second = 2710, third = 2711, fourth = 2712 }
luminous.field = {
	home = 101000100,
	yard = 101000101,
	ellinia = 101000000,
	library = 101000003,
	darkLibrary = 101000011,
	searchLibrary = 910142040,
	rageLibrary = 910142041,
	sanctum = 101000200,
	spar = 910142050,
	sparEnd = 910142051,
	ritual = 910600100,
}

function luminous.isLuminous(user: User): boolean
	return user.job == luminous.job.beginner or math.floor(user.job / 100) == 27
end

function luminous.start(npc: Npc, quest: Quest): boolean
	if quest.state == 1 then return true end
	if quest.state == 0 and quest:start(npc.id) then return true end
	npc:sayOk("You are not ready for this task yet.")
	return false
end

function luminous.complete(npc: Npc, quest: Quest): boolean
	if quest.state == 1 and quest:complete(npc.id) then return true end
	npc:sayOk("Finish the task and make room for the rewards before returning.")
	return false
end

function luminous.offer(npc: Npc, user: User, quest: Quest)
	if not luminous.isLuminous(user) or quest.state ~= 0 or not quest:canStart(npc.id) then return end
	if npc:askAccept(`Will you undertake #b{quest.name}#k?`) then
		luminous.start(npc, quest)
	end
end

function luminous.finish(npc: Npc, user: User, quest: Quest)
	if not luminous.isLuminous(user) or quest.state ~= 1 then return end
	npc:sayNext(`Let us see how you have done with #b{quest.name}#k.`)
	luminous.complete(npc, quest)
end

return luminous
