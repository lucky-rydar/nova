void AddLandPlotsScripts();
void AddPlaceableScripts();

// Called by the core's module loader; the name is derived from the folder name.
void Addmod_land_plotsScripts()
{
    AddLandPlotsScripts();
    AddPlaceableScripts();
}
