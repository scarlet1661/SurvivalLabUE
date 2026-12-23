"""Map material slots to the physical finish, independent of game mesh IDs."""
PRIMARIES = {'SM_FieldLoan'} | {
    'SM_'+body+scope+paint
    for body in ('LineLink','HillShade','TideStone')
    for scope in ('','Window','Far')
    for paint in ('','Echo','Fog')}
FURNITURE = {'SM_'+item for item in (
    'BellShort','PierShort','VisorOpen','VisorWindow','VisorFar','SailTail','BayTail',
    'RopePalm','DeckPalm','GullGuard','WheelGuard','MistTrim','EchoTrim',
    'Magazine','MagazineBlue','MagazineRed','LongCase','LongCaseBlue','LongCaseRed',
    'FieldSlide','DockKnife')}
EQUIPMENT = PRIMARIES | FURNITURE
SHORTS = {'SM_'+key+'32'+part for key in ('BellShort','PierShort')
          for part in ('','_Frame','_Slide','_Base')}

def finish(mesh,slot):
    if mesh=='SM_Apron' and slot=='Rubber':return 'YardRubber'
    if mesh not in EQUIPMENT and mesh not in SHORTS:
        return slot
    return {'Enamel':'KitSteel','Rubber':'KitGrip'}.get(slot,slot)
