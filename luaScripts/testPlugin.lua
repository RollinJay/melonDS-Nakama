
dofile "MelonMixLibrary.lua"

--AddGameCode appends the given u32 gamecode to the list of roms that the plugin manager will load the luaPlugins shader for.
AddGameCode(0xFFFFFFFF) --gamecode 0xFFFFFFFF means *any* game

local hudScale = 5
local aspectRatio = 1.0
-- The bottom screen, as a small map in a corner of the top one
local MiniMapShape = Push2DShapeData(ShapeBuilder2D:square()
    :fromBottomScreen()
    :fromPosition(0,0)
    :withSize(256,192)
    :placeAtCorner(_corner.TopLeft)
    :sourceScale(0.5)
    :fadeBorderSize(0,0,2.5,2.5)
    :opacity(0.85)
    :hudScale(hudScale)
    :build(aspectRatio)
)
local Screen3D  = Push3DShapeData(ShapeBuilder3D:square()
    :fromPosition(0,0)
    :withSize(256,192)
    :placeAtCorner(_corner.Center)
    :sourceScale(0.75)
    :hudScale(hudScale)
    :build(aspectRatio)
)

-- Set current shapes that should be loaded:
-- Set2DShapes for parts of the top screen's 2D layers, Set3DShapes for its 3D
-- polygons, and SetCompositionShapes for parts of either screen's final image
SetCompositionShapes{MiniMapShape}
Set3DShapes{Screen3D}

--Update Game scene to signal the shader to update
SetGameScene(3)
local miniMapIsup = true

function toggleMiniMap() --Function to toggle showing the bottom Screen as a miniMap
    miniMapIsup = not miniMapIsup 
    if miniMapIsup then
        SetCompositionShapes{MiniMapShape}
        SetGameScene(3)
    else
        SetCompositionShapes{}
        SetGameScene(2)
    end
end

--_Update is called once every frame by MelonDS
function Update()
    if KeyPress("K") then 
        toggleMiniMap() 
    end
    if KeyPress("Q") then 
        print(GetGameCode() or "none") --Prints the currently loaded rom's gamecode 
    end
end



