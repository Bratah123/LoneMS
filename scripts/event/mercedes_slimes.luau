local mercedes = require("lib/mercedes")
local tutorial = require("lib/mercedes_tutorial")

return {
    fields = { mercedes.field.slimes },
    returnField = mercedes.field.path,
    onEnter = function(instance: Instance, user: User, fieldId: number)
        user:setForcedStat(tutorial.tutorialStats)
    end,
}
