local mercedes = {}

mercedes.job = { beginner = 2002, first = 2300, second = 2310, third = 2311, fourth = 2312 }
mercedes.field = {
    battle = 910150000, frozenElluel = 910150001, path = 910150002,
    slimes = 910150003, chamber = 910150004, sleep = 910150005,
    dream = 910150006, movie = 910150007, elluel = 101050000,
    throne = 101050010, water = 101050020, spirit = 910150100,
    ellinia = 101000000, memory = 910150210, besieged = 910150220,
    occupied = 910150230, puppet = 931040000, orchid = 931040010,
    orchidFight = 931040011, muYoung = 105040300,
}
mercedes.npc = {
    freud = 1033200, afrien = 1033201, philius = 1033202,
    danika = 1033203, astilda = 1033204, entrance = 1033205,
    music = 1033206, spirit = 1033210, harp = 1033211,
    athena = 1012100, cutie = 1033233, orchid = 1033230,
}
mercedes.tutorialFields = { 910150000, 910150001, 910150002, 910150003, 910150004, 910150005, 910150006, 910150007 }
mercedes.tutorialSkills = { 20021166, 20021181 }
mercedes.medal = { awakening = 1142336, second = 1142337, third = 1142338, fourth = 1142339, hero = 1142340 }

function mercedes.isMercedes(user: User): boolean
    return user.job == mercedes.job.beginner or math.floor(user.job / 100) == 23
end

function mercedes.mark(user: User, id: number)
    user:quest(id):setRecord("1")
end

function mercedes.marked(user: User, id: number): boolean
    return user:quest(id).record == "1"
end

function mercedes.start(npc: Npc, quest: Quest): boolean
    if quest.state == 1 then
        return true
    end
    if quest.state ~= 0 or not quest:start() then
        npc:sayOk("You are not ready for this task yet.")
        return false
    end
    return true
end

function mercedes.complete(npc: Npc, quest: Quest): boolean
    if quest.state ~= 1 or not quest:complete() then
        npc:sayOk("Please finish the task and make room for your rewards.")
        return false
    end
    return true
end

function mercedes.talkQuest(npc: Npc, user: User, ids: { number }): boolean
    for _, id in ids do
        local quest = user:quest(id)
        if quest.state == 1 and quest:canComplete(npc.id) then
            npc:sayNext(`You have finished #b{quest.name}#k. Let us continue.`)
            quest:complete(npc.id)
            return true
        end
        if quest.state == 0 and quest:canStart(npc.id) then
            if npc:askAccept(`Will you undertake #b{quest.name}#k?`) then
                quest:start(npc.id)
            end
            return true
        end
    end
    return false
end

return mercedes
