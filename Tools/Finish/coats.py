"""Map material slots to the physical finish, independent of game mesh IDs."""
PRIMARIES = {'SM_FieldLoan'} | {
    'SM_'+body+scope+paint
    for body in ('LineLink','HillShade','TideStone')
    for scope in ('','Window','Far')
    for paint in ('','Echo','Fog')} | {'SM_Gale'+form+optic for form in ('L','H') for optic in ('','Window','Far')}
FURNITURE = {'SM_'+item for item in (
    'BellShort','PierShort','VisorOpen','VisorWindow','VisorFar','SailTail','BayTail',
    'RopePalm','DeckPalm','GullGuard','WheelGuard','MistTrim','EchoTrim',
    'Magazine','MagazineBlue','MagazineRed','LongCase','LongCaseBlue','LongCaseRed',
    'FieldSlide','DockKnife','GaleCase')}
EQUIPMENT = PRIMARIES | FURNITURE
SHORTS = {'SM_'+key+'32'+part for key in ('BellShort','PierShort')
          for part in ('','_Frame','_Slide','_Base')}

GLAZING={
    'SM_Depot', 'SM_ExchangeHalls', 'SM_NorthFreight', 'SM_NorthTransit', 'SM_NorthRail',
    'SM_BasinWorks', 'SM_BasinControl', 'SM_BasinPumps', 'SM_BasinQuay',
    'SM_MainHall', 'SM_TigerMouth'}

def finish(mesh,slot):
    if slot=='Panel':return 'Glass'
    if mesh in GLAZING and slot=='Glass':return 'SaltGlass'
    if mesh=='SM_Apron' and slot=='Rubber':return 'YardRubber'
    if mesh not in EQUIPMENT and mesh not in SHORTS:
        return slot
    return {'Enamel':'KitSteel','Rubber':'KitGrip'}.get(slot,slot)


if __name__=='__main__':
    # Rebind existing panels independently of geometry imports, preserving the
    # PBR sections on the installed pump models and the exchange.
    import unreal as u
    lib=u.EditorAssetLibrary
    for name in sorted(GLAZING):
        obj=lib.load_asset('/Game/Ridge/Field/'+name)
        panes=[i for i,s in enumerate(obj.get_editor_property('static_materials'))
               if str(s.get_editor_property('material_slot_name'))=='Glass']
        assert len(panes)==1,(name,panes)
        glass=lib.load_asset('/Game/Ridge/Materials/M_'+finish(name,'Glass'))
        assert glass
        if obj.get_material(panes[0])!=glass:
            obj.set_material(panes[0],glass)
            assert lib.save_loaded_asset(obj,False)
    u.log('[Ridge] GLAZING_OK '+str(len(GLAZING)))
