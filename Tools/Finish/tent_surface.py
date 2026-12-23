"""Use the same pigment and cloth response in the editable file and the review."""
def lining(mat):
    tree=mat.node_tree
    nodes=tree.nodes
    link=tree.links.new
    bs=next(n for n in nodes if n.type=='BSDF_PRINCIPLED')
    tint=nodes.new('ShaderNodeVertexColor')
    tint.location=(-930,800)
    gain=nodes.new('ShaderNodeVectorMath');gain.operation='MULTIPLY'
    gain.inputs[1].default_value=(2,2,2)
    link(tint.outputs[0],gain.inputs[0])
    gain.location=(-650,800)
    dye=nodes.new('ShaderNodeVectorMath');dye.operation='MULTIPLY'
    dye.location=(-300,690)
    link(bs.inputs['Base Color'].links[0].from_socket,dye.inputs[0])
    link(gain.outputs[0],dye.inputs[1])
    link(dye.outputs[0],bs.inputs['Base Color'])
    cloth=nodes.new('ShaderNodeMath');cloth.operation='MAXIMUM'
    cloth.location=(-350,210)
    cloth.inputs[1].default_value=.74
    link(bs.inputs['Roughness'].links[0].from_socket,cloth.inputs[0])
    link(cloth.outputs[0],bs.inputs['Roughness'])
    clasp=nodes.new('ShaderNodeMath');clasp.operation='GREATER_THAN'
    clasp.location=(-350,40)
    clasp.inputs[1].default_value=.38
    link(bs.inputs['Metallic'].links[0].from_socket,clasp.inputs[0])
    link(clasp.outputs[0],bs.inputs['Metallic'])
