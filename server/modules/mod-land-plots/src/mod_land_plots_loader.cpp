void AddLandPlotsScripts();
void AddLandDeedScripts();
void AddLandPlotApiScripts();
void AddPlaceableScripts();
void AddServiceNpcScripts();

// Called by the core's module loader; the name is derived from the folder name.
void Addmod_land_plotsScripts()
{
    AddLandPlotsScripts();
    AddLandDeedScripts();
    AddLandPlotApiScripts();
    AddPlaceableScripts();
    AddServiceNpcScripts();
}
