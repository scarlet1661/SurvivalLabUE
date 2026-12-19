// Offline UI study. One original, stationary harbour buoy and a moving screen.
// Only the viewport offset and the on-screen training state are simulated.
function makeTrial(T,renderer,prop,invalidate){
    const light=document.getElementById('reading'), curtain=document.getElementById('shutter');
    const W=864,H=716;
    const sample=new T.WebGLRenderTarget(W,H,{depthBuffer:true,stencilBuffer:false});
    sample.samples=renderer.capabilities.isWebGL2?2:0;
    const bay=new T.Scene(), camera=new T.PerspectiveCamera(38,W/H,.1,170);
    bay.background=new T.Color(0xc6d4d3);
    bay.fog=new T.FogExp2(0xb0c5c7,.023);
    const ambient=new T.HemisphereLight(0xfff7df,0x92a7ad,1.66);
    const sun=new T.DirectionalLight(0xffedcf,2.08);
    sun.position.set(-14,10,4);
    bay.add(ambient,sun);
    const colors=new Map(), cube=new T.BoxGeometry();
    function material(c){
        if(!colors.has(c))colors.set(c,new T.MeshLambertMaterial({color:c}));
        return colors.get(c);
    }
    function part(mesh,color,x,y,z){
        const item=new T.Mesh(mesh,material(color));
        item.position.set(x,y,z);bay.add(item);return item;
    }
    function box(x,y,z,w,h,d,color){
        const item=part(cube,color,x,y,z);
        item.scale.set(w,h,d);
        return item;
    }
    function drum(x,y,z,top,bottom,height,color){
        return part(new T.CylinderGeometry(top,bottom,height,32),color,x,y,z);
    }
    // The horizon, gantry, warehouses and reflections are geometry. No media
    // or target data are loaded from outside this file.
    let seed=17;
    const rand=()=>((seed=Math.imul(seed,1664525)+1013904223>>>0)/4294967296);
    const steel=0x39464b, rust=0x914d36, road=0x7f8480, cream=0xe9e1cf;
    const enamel=0xd45224, tar=0x253035, trim=0xffc052;
    for(let i=-7;i<=7;i++){
        const height=4+rand()*10;
        const hill=part(new T.ConeGeometry(9+rand()*8,height,9),0x788c8d,i*9,-1,-56-rand()*10);
        hill.rotation.y=i*.83;
    }
    box(0,-.23,-2,110,.38,100,0x4d7076);
    const glints=[0x92aaa8,0x6c8a8e,0x3c595e,0x7e9a9b];
    for(let i=0;i<210;i++){
        const x=(rand()-.5)*34,z=rand()*25-16;
        box(x,-.031+rand()*.016,z,.12+1.1*rand(),.009,.018+rand()*.075,glints[i%4]);
    }
    box(0,.47,-17,80,1.04,3,0x545f5c);
    box(0,1,-17,80,.15,3.1,0xa69879);
    for(let i=-9;i<=9;i++){
        const x=3.6*i, z=-18-rand()*3;
        box(x,.58,-15.45,.32,1.35,.23,steel);
        const h=1+Math.floor(rand()*3);
        for(let j=0;j<h;j++){
            const colour=[0x846552,0x835843,0x676c5b,0x54646a][Math.floor(rand()*4)];
            box(x,1.76+1.37*j,z,3.53,1.33,2.32,colour);
            box(x,2.38+1.37*j,z+.01,3.54,.07,2.42,steel);
            box(x+1.33,2.17+1.37*j,z+1.165,.47,.16,.02,cream);
        }
    }
    for(const x of [-9,10,21]){
        const z=x===10?-25:-30;
        for(const side of [-1,1]){
            const pole=box(x+side*1.7,4.45,z,.41,8.3,.92,rust);
            pole.rotation.z=side*.21;
        }
        box(x,8.55,z,5.15,.7,1.42,rust);
        box(x,10.02,z,.46,2.48,.56,steel);
        box(x+1.72,9.08,z,13.2,.42,.56,rust);
        box(x-2.2,9.77,z,1.85,1.1,1.2,cream);
        box(x-2.2,9.93,z+.61,1.65,.49,.03,steel);
        box(x+3.5,10.2,z,7.6,.092,.12,steel).rotation.z=-.27;
        box(x+6.9,7.4,z,.046,3.09,.09,steel);
        box(x+6.9,5.9,z,.37,.26,.21,trim);
    }
    for(const x of [-4,5]){
        const z=x<0?-4:-7;
        drum(x,.6,z,.34,.36,1.44,steel);
        drum(x,1.04,z,.35,.351,.25,0xb38850);
        drum(x,1.33,z,.43,.43,.13,tar);
    }
    // A worn navigation mark with a floating collar, access ladder and light.
    for(let i=0;i<16;i++){
        const a=i/16;
        box((rand()-.5)*.24,-.008,1+a*2.1,1.34-a*.84,.007,.06+rand()*.076,
            [0x815649,0x55676a,0x896e5c,0x676e64][i%4]);
    }
    drum(0,.124,0,.93,.76,.38,tar);
    drum(0,.325,0,.95,.95,.20,enamel);
    drum(0,.52,0,.66,.947,.196,enamel);
    drum(0,.66,0,.58,.6,.115,steel);
    drum(0,.94,0,.41,.53,.51,enamel);
    drum(0,1.32,0,.32,.416,.28,cream);
    drum(0,1.66,0,.23,.324,.42,enamel);
    drum(0,1.98,0,.22,.23,.23,tar);
    drum(0,2.13,0,.405,.405,.095,steel);
    drum(0,2.24,0,.188,.205,.18,trim);
    drum(0,2.48,0,.135,.155,.32,0xf5c551);
    drum(0,2.685,0,.175,.206,.09,tar);
    drum(0,2.935,0,.022,.022,.43,steel);
    for(const side of [-1,1]){
        box(.4*side,1.43,.18,.032,1.55,.032,steel).rotation.z=.045*side;
        box(-.65,1.0,.12*side,.031,.96,.031,steel);
    }
    for(let j=0;j<4;j++)box(-.65,.67+j*.23,0,.035,.035,.27,steel);
    // A physical sliding panel in front of the training marker.
    const cover=new T.Group();
    bay.add(cover);
    function screenBox(x,y,w,h,d,c,z=6){
        const o=box(x,y,z,w,h,d,c);cover.add(o);return o;
    }
    screenBox(0,2.5,3.5,6,.26,0x4a5757);
    for(let i=-5;i<=5;i++)screenBox(.294*i,2.5,.09,5.99,.11,0x354346,6.17);
    for(const sign of [-1,1]){
        screenBox(sign*1.7,2.5,.11,6,.28,tar,6.13);
        for(let i=0;i<11;i++)screenBox(sign*1.7,.01+i*.51,.116,.225,.05,0xc39b55,6.286);
    }
    screenBox(.66,2.8,.64,.4,.04,0xadb3a3,6.29);
    screenBox(.66,2.91,.57,.068,.05,steel,6.32);
    for(let i=0;i<3;i++)screenBox(.5,2.81-i*.056,.245,.017,.05,steel,6.32);
    camera.position.set(0,3.9,13);
    camera.lookAt(0,1.55,0);
    const readout=document.createElement('canvas');
    readout.width=W;readout.height=H;
    const ink=readout.getContext('2d'), markings=new T.CanvasTexture(readout);
    markings.colorSpace=T.SRGBColorSpace;
    markings.generateMipmaps=false;
    markings.minFilter=T.LinearFilter;
    // Copy only the rear display face from the model. The panel follows the
    // mesh silhouette and its real bevel, including during the move in.
    const face=prop.getObjectByName('Cobalt filter').geometry.getAttribute('position');
    const points=[],uv=[];
    for(let i=0;i<face.count;i+=3){
        if(face.getX(i)>-.957||face.getX(i+1)>-.957||face.getX(i+2)>-.957)continue;
        for(let j=i;j<i+3;j++){
            points.push(face.getX(j)-.0006,face.getY(j),face.getZ(j));
            uv.push(.5-face.getY(j)/.688,.5+(face.getZ(j)-1.19)/.57);
        }
    }
    if(points.length<9)throw new Error('Missing display face');
    const g=new T.BufferGeometry();
    g.setAttribute('position',new T.Float32BufferAttribute(points,3));
    g.setAttribute('uv',new T.Float32BufferAttribute(uv,2));
    const panel=new T.Mesh(g,new T.ShaderMaterial({
        uniforms:{bay:{value:sample.texture},marks:{value:markings}},
        vertexShader:'varying vec2 st; void main(){st=uv; gl_Position=projectionMatrix * modelViewMatrix * vec4(position,1.);}',
        fragmentShader:`uniform sampler2D bay, marks; varying vec2 st;
        void main(){
            vec4 fg=texture2D(marks,st);
            vec3 bg=texture2D(bay,st).rgb;
            float r=length((st-.5)*vec2(1.0,.9));
            bg=bg*(1.-smoothstep(.3,.72,r)*.61)*vec3(.86,1.,1.05)+vec3(.006,.011,.015);
            gl_FragColor=vec4(mix(bg,fg.rgb,fg.a),1.);
            #include <colorspace_fragment>
        }`,
        side:T.DoubleSide,toneMapped:false
    }));
    panel.visible=false;
    prop.add(panel);
    let width=W,height=H,x=.20,y=-.035,hidden=false,held=false,started=null,dirty=true;
    function marks(progress,state){
        ink.clearRect(0,0,W,H);
        const tx=W*(.5+x),ty=H*(.5+y);
        ink.lineCap='square';ink.lineJoin='round';
        const pale='#dde9e2',fresh='#9bf4c3',amber='#ffcc83';
        const accent=held?fresh:state==='blocked'?amber:pale;
        function line(x0,y0,x1,y1,width=2,color=pale){
            ink.beginPath();ink.lineWidth=width;ink.strokeStyle=color;
            ink.moveTo(x0,y0);ink.lineTo(x1,y1);ink.stroke();
        }
        function label(text,a,b,size,color,align='left'){
            ink.font='600 '+size+'px "Segoe UI","Microsoft YaHei",sans-serif';
            ink.fillStyle=color;ink.textAlign=align;ink.textBaseline='middle';ink.fillText(text,a,b);
        }
        const backdrop=ink.createLinearGradient(0,0,0,H);
        backdrop.addColorStop(0,'#071519d9');backdrop.addColorStop(.21,'#07151900');
        backdrop.addColorStop(.75,'#07151900');backdrop.addColorStop(1,'#071519e5');
        ink.fillStyle=backdrop;ink.fillRect(0,0,W,H);
        ink.shadowColor='#001219';ink.shadowBlur=4;
        label('TG   /   17',51,56,24,pale);
        label('泊灯港   ·   试镜',W-49,56,23,pale,'right');
        for(let i=-9;i<=9;i++){
            const px=W*.5+i*24;
            if(i===0){line(px-7,56,px,46,3,amber);line(px,46,px+7,56,3,amber)}
            else line(px,46,px,46+(i%3===0?15:7),2,'#d2e2de');
        }
        const cx=W/2,cy=H/2;
        // Keep the scene centre clear. The small brackets identify only
        // the visible training buoy; they vanish on cover or window exit.
        for(const s of [-1,1]){
            line(cx+14*s,cy,cx+48*s,cy,2.5,pale);
            line(cx,cy+14*s,cx,cy+35*s,2.5,pale);
            for(let i=1;i<=4;i++){
                const k=cx+(44+22*i)*s;
                line(k,cy-4,k,cy+4,1.5,'#e2ede3af');
            }
        }
        ink.fillStyle=held?fresh:amber;
        ink.beginPath();ink.arc(cx,cy,3,0,Math.PI*2);ink.fill();
        if(state!=='blocked'&&state!=='gone'){
            const dx=94-progress*12,dy=142-progress*10;
            for(const s of [-1,1])for(const v of [-1,1]){
                const a=tx+dx*s,b=ty+dy*v;
                line(a,b,a-25*s,b,held?4:3,accent);
                line(a,b,a,b-25*v,held?4:3,accent);
            }
            label('06',tx,ty-dy-20,21,accent,'center');
        }
        const caption={seek:'取景',settle:'捕捉中',held:'已捕捉',gone:'脱离视窗',blocked:'视线遮挡'}[state];
        label(caption,53,H-56,29,accent);
        label('模拟   /   06',W-51,H-57,22,pale,'right');
        for(let i=0;i<12;i++){
            const a=cx-138+i*23;
            line(a,H-56,a+14,H-56,5,i<Math.round(progress*12)?(held?fresh:amber):'#c2d3ce65');
        }
        markings.needsUpdate=true;
        if(light.dataset.state!==state){
            light.dataset.state=state;
            light.textContent={seek:'拖动浮标至镜窗中心',settle:'保持居中，等待捕捉',held:'已捕捉，试试移开或遮挡',gone:'浮标出窗，向回拖动',blocked:'视线中断，捕捉已解除'}[state];
        }
    }
    function clear(){
        held=false;started=null;
    }
    function centered(){return Math.hypot(x*W/H,y)<.075}
    function outside(){return Math.abs(x)>.45||Math.abs(y)>.47}
    function update(){
        dirty=true;invalidate();
    }
    return {
        windowSize(w,h){width=Math.max(1,w);height=Math.max(1,h)},
        show(on){
            panel.visible=on; x=.20;y=-.035;hidden=false;clear();
            curtain.setAttribute('aria-pressed','false');
            curtain.textContent='模拟遮挡';
            update();
        },
        resetTime(){clear();update()},
        move(dx,dy){
            x=T.MathUtils.clamp(x+dx/width,-.72,.72);
            y=T.MathUtils.clamp(y+dy/height,-.78,.78);
            if(outside()||(!held&&!centered()))clear();
            update();
        },
        nudge(key){
            this.move((key==='ArrowLeft'?-.04:key==='ArrowRight'? .04:0)*width,
                (key==='ArrowUp'?-.035:key==='ArrowDown'? .035:0)*height);
        },
        occlude(){
            hidden=!hidden;
            clear();
            curtain.setAttribute('aria-pressed',String(hidden));
            curtain.textContent=hidden?'移开遮挡':'模拟遮挡';
            update();
        },
        draw(steady){
            if(dirty){
                cover.visible=hidden;
                camera.setViewOffset(W,H,-x*W,-y*H,W,H);
                const before=renderer.getRenderTarget();
                try{renderer.setRenderTarget(sample);renderer.render(bay,camera)}
                finally{renderer.setRenderTarget(before)}
                dirty=false;
            }
            const now=performance.now(),off=outside();
            let state='seek',progress=0;
            if(off||hidden||document.hidden){
                clear();state=hidden?'blocked':'gone';
            }else if(!held&&steady&&centered()){
                if(started===null)started=now;
                progress=Math.min(1,(now-started)/670);
                if(progress>=1)held=true;
                state='settle';
            }else if(!held)started=null;
            if(held){state='held';progress=1}
            marks(progress,state);
            return state==='settle';
        }
    };
}
