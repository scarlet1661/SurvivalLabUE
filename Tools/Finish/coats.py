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

def finish(mesh,slot):
    if mesh not in EQUIPMENT:
        return slot
    return {'Enamel':'KitSteel','Rubber':'KitGrip'}.get(slot,slot)
