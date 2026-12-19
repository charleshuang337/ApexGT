"""Build the game's real UE material graphs and texture assets. Run via ue.ps1 materials."""
import os
import pathlib
import unreal as ue

root = pathlib.Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
art = root / 'Tools' / 'Baked'
dst = '/Game/Surface'
assets = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
lib = ue.MaterialEditingLibrary
P = ue.MaterialProperty
assets.make_directory(dst)

def put(obj, **props):
    for k, v in props.items():
        obj.set_editor_property(k, v)
    return obj

def load(name):
    obj = assets.load_asset(dst + '/' + name)
    if not obj:
        raise RuntimeError('Missing asset ' + name)
    return obj

def textures():
    jobs = []
    for f in sorted(art.glob('T_*.*')):
        name = dst + '/' + f.stem
        if assets.does_asset_exist(name) and not (art / 'refresh').exists():
            continue
        if f.suffix.lower() not in ['.png','.hdr','.jpg']:
            continue
        job = put(ue.AssetImportTask(), filename=str(f),
                  destination_path=dst, automated=True, replace_existing=True,
                  replace_existing_settings=True, save=True)
        jobs.append(job)
    if jobs:
        tools.import_asset_tasks(jobs)
        for job in jobs:
            if not job.get_editor_property('imported_object_paths'):
                raise RuntimeError('Texture import failed ' + job.get_editor_property('filename'))
            for o in job.get_objects():
                if isinstance(o,ue.Texture2D):
                    if o.get_name().endswith(('TrackN','RoadN','BarrierN','VergeN','BallastN','SparseN','ConcreteN')):
                        put(o, srgb=False, flip_green_channel=True,
                            compression_settings=ue.TextureCompressionSettings.TC_NORMALMAP)
                    elif o.get_name() in ['T_TrackR','T_BarrierR','T_VergeR','T_BallastR','T_SurfaceNoise','T_TrackWeather','T_Abrasion']:
                        put(o,srgb=False,compression_settings=ue.TextureCompressionSettings.TC_MASKS)
                    else:
                        put(o, srgb=True, compression_settings=ue.TextureCompressionSettings.TC_DEFAULT)
                    assets.save_loaded_asset(o)
                elif isinstance(o,ue.TextureCube):
                    put(o,max_texture_size=1024)
                    assets.save_loaded_asset(o)
    ue.log('APEX imported ' + str(len(jobs)) + ' textures')

def graph(kind):
    key='M_'+kind
    if assets.does_asset_exist(dst+'/'+key):
        mat=load(key)
        lib.delete_all_material_expressions(mat)
    else:
        mat=tools.create_asset(key,dst,ue.Material,ue.MaterialFactoryNew())
    unlit = kind in ['Light','Sky','Smoke','Panel','Wake','Sheet','Streak','Glaze']
    put(mat,two_sided=True,blend_mode=(ue.BlendMode.BLEND_MASKED if kind in ['Mask','Foliage','Print','Crown','Meadow'] else
        ue.BlendMode.BLEND_TRANSLUCENT if kind in ['Smoke','Spin','Letter','Wake','Sheet','Streak','Glaze'] else ue.BlendMode.BLEND_OPAQUE),
        shading_model=ue.MaterialShadingModel.MSM_UNLIT if unlit else
        ue.MaterialShadingModel.MSM_CLEAR_COAT if kind=='Paint' else ue.MaterialShadingModel.MSM_DEFAULT_LIT)
    if kind=='Sky':
        put(mat, is_sky=True)
    if kind in ['Wake','Smoke','Sheet','Streak']:
        put(mat, enable_responsive_aa=True)
    if kind in ['Fan','Crown','Meadow','Finish']:
        put(mat, used_with_instanced_static_meshes=True)
    def node(t,x,y,**kwargs):
        return put(lib.create_material_expression(mat,getattr(ue,'MaterialExpression'+t),x,y),**kwargs)
    def link(a,b,pin,out=''):
        if isinstance(a,tuple):
            a,out=a
        if not lib.connect_material_expressions(a,out,b,pin):
            raise RuntimeError('Cannot link '+str(a)+' to '+str(b)+' '+pin+' '+out)
    def end(a,prop,out=''):
        if not lib.connect_material_property(a,out,getattr(P,'MP_'+prop)):
            raise RuntimeError('Invalid '+key+' '+prop+' '+out)
    def math(op,a,b,x,y):
        n=node(op,x,y)
        link(a,n,'A')
        link(b,n,'B')
        return n
    def scalar(name,value,x,y):
        return node('ScalarParameter',x,y,parameter_name=name,default_value=value)
    def tex(t,name,x,y):
        sample=ue.MaterialSamplerType.SAMPLERTYPE_COLOR
        if t.endswith(('TrackN','RoadN','BarrierN','VergeN','BallastN','SparseN','ConcreteN')):sample=ue.MaterialSamplerType.SAMPLERTYPE_NORMAL
        elif t.endswith(('TrackR','BarrierR','VergeR','BallastR','SparseR','ConcreteR','SurfaceNoise','TrackWeather','Abrasion')):sample=ue.MaterialSamplerType.SAMPLERTYPE_MASKS
        return node('TextureSampleParameter2D',x,y,parameter_name=name,texture=load(t),sampler_type=sample)
    def mix(a,b,r,x,y):
        n=node('LinearInterpolate',x,y)
        for v,k in [(a,'A'),(b,'B'),(r,'Alpha')]:link(v,n,k)
        return n
    def val(number,x,y):return node('Constant',x,y,r=float(number))
    def v3(r,g,b,x,y):return node('Constant3Vector',x,y,constant=ue.LinearColor(r,g,b,1))
    def mul(a,b,x,y):return math('Multiply',a,b,x,y)
    def add(a,b,x,y):return math('Add',a,b,x,y)
    def enum(t,n):
        return getattr(t,next(k for k in dir(t) if k.replace('_','').lower()==n.lower()))
    def hlsl(filename,params,x,y):
        args=[put(ue.CustomInput(),input_name=k) for k in params.keys()]
        n=node('Custom',x,y,inputs=args,description=filename,output_type=enum(ue.CustomMaterialOutputType,'cmotfloat3'),
                code=(root/'Tools'/(filename+'.hlsl')).read_text(encoding='utf8'))
        for label,expr in params.items():link(expr,n,label)
        return n
    def vector(n,clr,x,y):
        return node('VectorParameter',x,y,parameter_name=n,default_value=ue.LinearColor(*clr))
    if kind in ['Foliage','Crown','Meadow']:
        put(mat,shading_model=enum(ue.MaterialShadingModel,'msmtwosidedfoliage'))
    def nearby(reflect,cube):
        # The emissive contribution is bounded and varies with view angle.
        road=node('TextureObjectParameter',-2600,-2134,parameter_name='RoadField',texture=load('T_White'),
                  sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_COLOR)
        return hlsl('paint-motion',{
            'Ray':reflect,'SkyLight':cube,'RoadField':road,
            'Enabled':scalar('HasField',0.,-2210,-2600),
            'Station':vector('Station',[0.,1.,1.,1.],-2130,-2230),
            'TrackAxis':vector('TrackAxis',[1.,0.,0.,1.],-2090,-1990),
            'Air':vector('Air',[0.,0.,0.,1.],-2120,-1710)},-1320,-2077)
    if kind=='Visor':
        put(mat,material_domain=ue.MaterialDomain.MD_POST_PROCESS,
            blend_mode=ue.BlendMode.BLEND_OPAQUE,shading_model=ue.MaterialShadingModel.MSM_UNLIT)
        scene=node('SceneTexture',-1215,-430,scene_texture_id=enum(ue.SceneTextureId,'ppipostprocessinput0'))
        optical=hlsl('glass',{'Scene':scene,'RaceSeconds':scalar('RaceSeconds',0,-975,0),
            'RainStrength':scalar('RainStrength',0,-975,222),
            'ScreenData':vector('ScreenData',[0.,0.,0.,1.],-2495,1752),
            'VehicleSpeed':scalar('VehicleSpeed',0,-975,426),'ClosedCar':scalar('ClosedCar',0,-975,673),
            'BladePhase':scalar('BladePhase',0,-975,921),
            'GlassPivot':vector('GlassPivot',(1.23,.219,-.369,1),-1540,896),
            'GlassForward':vector('GlassForward',(.39,0,-.069,1),-1540,1110),
            'GlassRight':vector('GlassRight',(0,1,0,1),-1540,1314),
            'GlassUp':vector('GlassUp',(.16,0,.98,1),-1540,1521)},-400,0)
        end(optical,'EMISSIVE_COLOR')
        lib.recompile_material(mat)
        assets.save_loaded_asset(mat,False)
        ue.log('APEX saved Visor')
        return
    tint=node('VectorParameter',-700,215,parameter_name='Tint',default_value=ue.LinearColor(1,1,1,1))
    if kind=='Sky':
        cubemap=node('TextureSampleParameterCube',-980,-120,texture=load('T_Horizon'),parameter_name='Sky',
            sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        direction=node('CameraVectorWS',-1500,-100)
        rays=hlsl('sky-direction',{'ViewToEye':direction,'ProbeFloor':scalar('ProbeFloor',.47,-1521,223),
            'RaceSeconds':scalar('SkySeconds',0.,-1573,461),'CloudAmount':scalar('Cloud',0.,-1562,678)},-1253,202)
        link(rays,cubemap,'UVs')
        sky=mul(cubemap,tint,-430,-150)
        cloudy=node('TextureSampleParameterCube',-980,-705,texture=load('T_Cloud'),parameter_name='Storm',sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        link(rays,cloudy,'UVs')
        shadow=mul(cloudy,node('VectorParameter',-730,-920,parameter_name='Haze',default_value=ue.LinearColor(.54,.59,.66,1)),-516,-696)
        clouds=scalar('Cloud',0,-447,-476)
        radiance=hlsl('sky-radiance',{'ViewToEye':direction,'CloudMap':mix(sky,shadow,clouds,-164,-447),
            'NightLevel':scalar('NightLevel',0,-383,867),'Dusk':scalar('Dusk',0,-383,723),'Overcast':clouds,'RaceSeconds':scalar('SkySeconds',0.,-265,1059),
            'RainLevel':scalar('RainLevel',0.,-539,1390),'SunVector':vector('SunVector',[.54,-.62,.56,1],-690,942)},274,-160)
        end(radiance,'EMISSIVE_COLOR')
    else:
        base=tex('T_Spray' if kind=='Wake' else 'T_White','Base',-1100,-250)
        color=node('VertexColor',-1330,60)
        shade=math('Multiply',color,color,-1100,100)
        rgb=math('Multiply',base,shade,-770,-220)
        rgb=math('Multiply',rgb,tint,-460,-215)
        if kind in ['Streak','Sheet']:
            keys={'UV':node('TextureCoordinate',-1951,1576)}
            if kind=='Sheet':
                keys['RaceTime']=scalar('RaceTime',0.,-1715,1821)
            falloff=hlsl('sheet' if kind=='Sheet' else 'streak',keys,-1430,1604)
            mask=node('ComponentMask',-837,1530,r=True,g=False,b=False,a=False)
            energy=node('ComponentMask',-871,1911,r=False,g=True,b=False,a=False)
            link(falloff,mask,'')
            link(falloff,energy,'')
            rgb=mul(rgb,energy,-654,1812)
            alpha=mul(mask,(color,'A'),-622,1543)
            edge=node('DepthFade',-291,1665,fade_distance_default=1.26 if kind=='Sheet' else 1.02)
            link(alpha,edge,'Opacity')
            end(edge,'OPACITY')
        if kind=='Suit':
            rgb=hlsl('glove',{'Local':node('LocalPosition',-2341,2010),'Bind':node('TextureCoordinate',-2150,1802),'Original':rgb},-1492,2247)
        if kind=='Wishbone':
            point=node('PreSkinnedPosition',-2140,1841)
            offset=vector('Upright',[0.,0.,0.,1.],-1977,1278)
            for k,name in enumerate(['LinkX','LinkY','LinkZ']):
                axis=vector(name,[0.,0.,0.,1.],-1900,1584+321*k)
                coord=node('ComponentMask',-1690,1735+321*k,r=(k==0),g=(k==1),b=(k==2),a=False)
                link(point,coord,'')
                offset=add(offset,mul(axis,coord,-1441,1627+321*k),-1160+k*235,1444+289*k)
            end(mul(offset,(color,'A'),-276,1839),'WORLD_POSITION_OFFSET')
        if kind in ['Laminate','Paint']:
            inputs={'Local':node('LocalPosition',-2540,3067),'Original':rgb,
                'Normal':node('PixelNormalWS',-2310,3417),'View':node('CameraVectorWS',-2247,3607)}
            if kind=='Paint':
                beads=hlsl('clear-water',{'Wetness':scalar('BodyWater',0.,-2768,-1382),
                        'Motion':vector('BeadMotion',[0.,0.,0.,1.],-2768,-1620),
                        'LocalPoint':node('LocalPosition',-2770,-1032)},-1720,-1548)
                inputs['Film']=beads
            rgb=hlsl('paint-layer' if kind=='Paint' else 'carbon',inputs,-1106,3097)
        if kind=='Foliage':
            # A distant stand of trees carries lighting in the crown texture.
            # A common upward shading normal keeps both crossed planes in agreement.
            put(mat,tangent_space_normal=False)
            # World-space normals already share an orientation on both faces.
            # An extra TwoSidedSign would turn the back of each card upside down.
            hemisphere=v3(.036,.019,.999,-969,-1687)
            end(hemisphere,'NORMAL')
        if kind in ['Foliage','Crown']:
            tintLeaf=v3(.29,.356,.327,-432,-870) if kind=='Foliage' else v3(.40,.463,.43,-432,-870)
            rgb=mul(rgb,tintLeaf,-229,-727)
        if kind in ['Crown','Meadow']:
            # Vertex alpha stores continuous flexibility. A trunk does not sway with the tips.
            inst=node('PerInstanceRandom',-1630,1280)
            t=mul(node('Time',-1710,1524),val(.52 if kind=='Meadow' else .23,-1649,1661),-1415,1570)
            freq=add(t,mul(inst,val(6,-1411,1350),-1198,1397),-1005,1573)
            sine=node('Sine',-781,1547)
            link(freq,sine,'')
            breeze=mul((color,'A'),sine,-571,1347)
            wind=v3(1.55,.61,.03,-497,1618) if kind=='Meadow' else v3(6.8,2.9,.84,-497,1618)
            end(mul(wind,breeze,-230,1539),'WORLD_POSITION_OFFSET')
            variation=add(val(.79,-1180,-825),mul(inst,val(.39,-1190,-1000),-921,-810),-728,-962)
            rgb=mul(rgb,variation,-367,-1030)
        if kind in ['Crown','Meadow','Foliage']:
            # Thin leaves transmit sunlight on the shadowed side. Tree trunks keep the opaque branch shader.
            scattering=v3(.52,.584,.422,-611,-1144) if kind=='Meadow' else v3(.41,.475,.349,-611,-1144)
            end(mul(rgb,scattering,-185,-1155),'SUBSURFACE_COLOR')
            end(mul(rgb,val(.09,-604,-659),-245,-441),'EMISSIVE_COLOR')
        if kind=='Pennant':
            folds=hlsl('pennant',{'FlagUV':node('TextureCoordinate',-1689,820),
                'LocalPoint':node('LocalPosition',-1654,1001),
                'WindTime':scalar('WindTime',0,-1755,1271),
                'WindLoad':scalar('WindLoad',.7,-1724,1501)},-1077,1336)
            end(folds,'WORLD_POSITION_OFFSET')
            end(mul(rgb,val(.115,-702,-612),-356,-600),'EMISSIVE_COLOR')
        if kind=='Fan':
            phase=node('PerInstanceRandom',-1440,790)
            reaction=hlsl('supporters',{'Seed':phase,'PositionWS':node('WorldPosition',-1543,1014),
                'RaceTime':scalar('RaceTime',0.,-1630,1216),
                'Excitement':scalar('Excitement',0.,-1592,1405),
                'FlexWeight':(color,'A'),'PassingCar':vector('PassingCar',(0.,0.,0.,1.),-1620,1623)},-962,1144)
            end(reaction,'WORLD_POSITION_OFFSET')
            variation=add(val(.76,-1285,-1543),mul(phase,val(.49,-1154,-1228),-934,-1467),-624,-1326)
            rgb=mul(rgb,variation,-410,-964)
            end(mul(rgb,val(.157,-661,-606),-244,-585),'EMISSIVE_COLOR')
        if kind in ['Road','Verge','Barrier','Ballast','Concrete']:
            rootname='T_'+('Track' if kind=='Road' else kind)
            nmap=tex(rootname+'N','Normal',-1830,875)
            smap=tex(rootname+'R','RoughMap',-1850,1235)
            wet=scalar('Wet',0,-1100,1480)
            dry_rough=add(val(.22,-1360,1198),mul((smap,'R'),val(.71,-1670,1430),-1380,1380),-1030,1250)
            norm=scalar('Grain',{'Road':.48,'Verge':.85,'Barrier':.49,'Ballast':.83,'Concrete':.47}[kind],-1530,900)
            dry_tint=rgb
            if kind=='Road':
                field=tex('T_SurfaceNoise','Film',-2440,2779)
                grid=node('TextureCoordinate',-3410,2742)
                coeff=node('VectorParameter',-3380,2960,parameter_name='WaterUV',default_value=ue.LinearColor(.13,-.0003,.033,.001))
                # Map track metres and lateral offsets to row/column centres of a 15-wide grid.
                scale=node('ComponentMask',-3120,2990,r=True,g=True,b=False,a=False)
                link(coeff,scale,'')
                addend=node('AppendVector',-2894,3221)
                link(coeff,addend,'A','B')
                link(coeff,addend,'B','A')
                link(add(mul(grid,scale,-2886,2739),addend,-2690,2964),field,'UVs')
                wet=mix(wet,(field,'R'),scalar('LiveWater',0,-2101,3027),-1770,2367)
                uv=node('TextureCoordinate',-2330,-815,u_tiling=.185,v_tiling=.084)
                patch=tex('T_TrackWeather','Patches',-2042,-720)
                link(uv,patch,'UVs')
                puddle=add(mul((patch,'R'),val(.82,-1822,-1000),-1515,-1004),val(.15,-1520,-1200),-1155,-969)
                gloss=add(val(.045,-951,1630),mul(puddle,val(.24,-1180,1805),-920,1780),-682,1502)
                ponds=hlsl('road-film',{'Depth':wet,'Micro':puddle,'TrackUV':uv},-1368,3542)
                film_channels=[]
                for ch in range(3):
                    part=node('ComponentMask',-1021,3650+ch*137,r=(ch==0),g=(ch==1),b=(ch==2),a=False)
                    link(ponds,part,'')
                    film_channels.append(part)
                wet,gloss,flowNormal=film_channels
                macro=add(mul((patch,'G'),val(.43,-1585,-512),-1273,-620),val(.736,-1260,-810),-976,-639)
                aggregate=tex('T_Tarmac','Aggregate',-2230,-1534)
                link(node('TextureCoordinate',-2550,-1595,u_tiling=.27,v_tiling=.31),aggregate,'UVs')
                granite=mul(aggregate,shade,-1760,-1583)
                tar=mul(rgb,v3(1.05,1.22,1.44,-785,-1733),-464,-1717)
                dry_tint=mul(mix(tar,granite,scalar('Gravel',.235,-1286,-1834),-778,-1525),macro,-210,-488)
                # A second texture repeats every 64 metres, with the deposits concentrated near the outside.
                dust=tex('T_Abrasion','RubberDeposits',-2484,-2130)
                link(node('TextureCoordinate',-2845,-2140,u_tiling=1/7.15,v_tiling=.03125),dust,'UVs')
                rub=add(val(.303,-1846,-2191),mul((dust,'R'),val(.794,-2046,-2394),-1815,-2443),-1509,-2131)
                dry_tint=mul(dry_tint,rub,-458,-2171)
                dry_rough=mul(dry_rough,add(val(.661,-1245,-2407),mul((dust,'G'),val(.406,-1525,-2591),-1241,-2709),-961,-2387),-583,-2429)
                # Alpha is inverse deposited rubber. Existing surfaces without
                # the mask and all service lanes carry the neutral value 1.
                clean=node('OneMinus',-2470,-3035)
                link(color,clean,'','A')
                sheen=mix(val(1,-2400,-2830),val(.716,-2400,-3040),clean,-1910,-2948)
                dry_rough=mul(dry_rough,sheen,-1088,-2688)
                gloss=mul(gloss,mix(val(1,-1290,2157),val(.79,-1234,2228),clean,-930,2192),-885,2033)
                amount=mul(wet,add(val(.61,-870,2224),mul(puddle,val(.35,-991,2245),-782,2392),-555,2232),-311,2110)
                rgb=mul(dry_tint,mix(v3(1,1,1,-658,-1248),v3(.34,.39,.46,-634,-1083),amount,-346,-1022),-32,-681)
                norm=mix(norm,flowNormal,wet,-695,1934)
            else:
                gloss=val(.47,-839,1502)
                rgb=mul(dry_tint,mix(val(1,-564,-830),val(.62,-535,-976),wet,-310,-880),-52,-541)
            if kind=='Verge':
                variation=tex('T_TrackWeather','Mowing',-2042,-720)
                link(node('TextureCoordinate',-2400,-720,u_tiling=.091,v_tiling=.088),variation,'UVs')
                dye=mix(v3(.62,.78,.731,-1504,-1216),v3(1.11,1.15,.91,-1504,-1431),(variation,'G'),-984,-1144)
                detail=tex('T_Sparse','DetailGround',-2457,-2477)
                link(node('TextureCoordinate',-2645,-2721,u_tiling=.82,v_tiling=.64),detail,'UVs')
                weight=mul((variation,'R'),val(.56,-1640,-2591),-1312,-2095)
                rgb=mul(mix(rgb,mul(detail,v3(.83,.98,.81,-1094,-2267),-1457,-2417),weight,-819,-1807),dye,-327,-980)
                relief=tex('T_SparseN','GrassNormal',-1940,-3191)
                link(node('TextureCoordinate',-2138,-3497,u_tiling=.82,v_tiling=.64),relief,'UVs')
                nmap=mix(nmap,relief,weight,-1069,-3212)
            if kind=='Concrete':
                rgb=mul(rgb,v3(1.42,1.36,1.37,-760,-1990),-374,-1586)
                gloss=val(.234,-860,1790)
            end(mix(dry_rough,gloss,wet,-419,1330),'ROUGHNESS')
            normals=mix(v3(0,0,1,-985,820),nmap,norm,-339,756)
            if kind=='Road':
                waves=hlsl('ripples',{'AsphaltUV':node('TextureCoordinate',-2017,3531),'RainAmount':scalar('RainAmount',0,-1915,3770),
                    'TimeSeconds':scalar('TimeSeconds',0,-1940,3930),'FilmDepth':wet},-1317,3610)
                normals=add(normals,waves,-111,1804)
            end(normals,'NORMAL')
        if kind=='Glaze':
            # Tinted glass with a low-angle reflection and a view of the cabin behind it.
            env=node('TextureSampleParameterCube',-1610,-1010,texture=load('T_Horizon'),parameter_name='Environment',
                    sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
            reflect=node('ReflectionVectorWS',-1840,-1150)
            link(reflect,env,'UVs')
            env=nearby(reflect,env)
            edge=node('Fresnel',-1120,-1290,exponent=2.48)
            weight=mul(add(edge,val(.155,-1160,-1433),-893,-1290),scalar('Reflection',.6,-815,-1441),-635,-1282)
            clip=node('Clamp',-967,-981,min_default=0.,max_default=3.1)
            link(env,clip,'')
            rgb=add(mul(rgb,val(.48,-1309,-557),-796,-654),mul(clip,weight,-301,-927),-215,-660)
            end(add(val(.573,-329,712),mul(edge,val(.397,-881,703),-680,562),-254,518),'OPACITY')
        if kind=='Spin':
            wheel=hlsl('spokes',{
               'UV':node('TextureCoordinate',-1790,-1656,coordinate_index=0),
               'Shutter':scalar('Shutter',1.,-1750,-1475),
               'Angle':scalar('Angle',0.,-1750,-1321),
               'Face':scalar('Side',1.,-1750,-1189),
               'Count':scalar('Spokes',14.,-1750,-997)},-969,-1098)
            opacity=node('ComponentMask',-650,-1150,r=True,g=False,b=False,a=False)
            light=node('ComponentMask',-650,-955,r=False,g=True,b=False,a=False)
            link(wheel,opacity,'')
            link(wheel,light,'')
            end(opacity,'OPACITY')
            rgb=mul(rgb,light,-391,-814)
        if kind=='Letter':
            end(mul((base,'A'),scalar('Opacity',1.,-770,-565),-434,-453),'OPACITY')
        if kind=='Disc':
            glow=vector('Heat',[0.,0.,0.,1.],-757,-663)
            end(glow,'EMISSIVE_COLOR')
        if kind=='Tyre':
            arc=scalar('Angular',0.,-1485,-624)
            air=scalar('Deflation',0.,-1233,1468)
            water=scalar('Film',0.,-1650,-818)
            contact=hlsl('rubber',{
              'Local':node('PreSkinnedPosition',-1690,1000),
              'Axle':vector('Axle',[0.,1.,0.,1.],-1572,1440),
              'Vertical':vector('Vertical',[0.,0.,1.,1.],-1558,1733),
              'Radius':scalar('Radius',35.5,-1176,960),
              'Sink':scalar('Sink',0.,-1180,1120),
              'Lateral':scalar('Lateral',0.,-1180,1287),
              'Deflation':air},-440,1389)
            end(contact,'WORLD_POSITION_OFFSET')
            uv=node('TextureCoordinate',-2600,-330,coordinate_index=0)
            turn=scalar('Turn',0.,-2741,-767)
            shift=node('AppendVector',-2456,-635)
            link(val(0,-2641,-582),shift,'A')
            link(turn,shift,'B')
            rolling=add(uv,shift,-2228,-532)
            link(rolling,base,'UVs')
            streak=tex('T_White','Swept',-1740,-1193)
            worn=tex('T_Rubber','Rubber',-1563,-1511)
            link(rolling,worn,'UVs')
            rgb=hlsl('tread',{'UV':uv,'Rolled':rolling,'Original':rgb,'Angular':arc,'Swept':streak,
                 'Scuff':worn,'Wear':scalar('Wear',0,-919,-1097),'Deflation':air,
                 'Stripe':vector('Stripe',[1.,.7,.02,1.],-1633,-1421),'Film':water},-171,-789)
            boundary=hlsl('belt-film',{'UV':uv,'Rotated':rolling,'Water':water,'Shutter':arc,
                         'Kind':scalar('TreadKind',0.,-1630,-2140)},-1026,-2330)
            belt=[]
            for ch in range(3):
                part=node('ComponentMask',-726,-2570+ch*134,r=(ch==0),g=(ch==1),b=(ch==2),a=False)
                link(boundary,part,'')
                belt.append(part)
            rgb=add(mul(rgb,belt[1],-432,-778),belt[2],-200,-832)
            end(belt[0],'ROUGHNESS')
        if kind in ['Mask','Print','Foliage','Crown','Meadow']:
            if kind in ['Crown','Meadow']:
                coverage=node('PerInstanceFadeAmount',-1433,1842)
                end(mul((base,'A'),coverage,-417,1877),'OPACITY_MASK')
            else:
                end(base,'OPACITY_MASK','R' if kind=='Print' else 'A')
            put(mat,opacity_mask_clip_value=.16 if kind in ['Crown','Meadow','Foliage'] else .33)
        elif kind=='Wake':
            fade=node('DepthFade',-153,356,fade_distance_default=38.0)
            link(mul((base,'A'),(color,'A'),-515,323),fade,'Opacity')
            end(fade,'OPACITY')
        elif kind=='Smoke':
            end(math('Multiply',(base,'A'),(color,'A'),-360,300),'OPACITY')
        if unlit:
            end(rgb,'EMISSIVE_COLOR')
        else:
            end(rgb,'BASE_COLOR')
            coord=node('TextureCoordinate',-980,495,coordinate_index=1)
            for i,p in enumerate(['ROUGHNESS','METALLIC']):
                c=node('ComponentMask',-650,465+160*i,r=(i==0),g=(i==1),b=False,a=False)
                link(coord,c,'')
                if kind=='Paint' and i==0:
                    sparkle=node('ComponentMask',-386,-1660,r=False,g=False,b=True,a=False)
                    link(beads,sparkle,'')
                    c=add(c,mul(sparkle,val(-.08,-678,-1889),-449,-1769),-178,-1752)
                if p=='METALLIC' or kind not in ['Road','Verge','Barrier','Ballast','Tyre']:end(c,p)
            if kind=='Paint':
                # UE 5.8 SceneTypes.h hides MP_CustomData0/1 from the Python names.
                for idx,key,value in [(16,'Lacquer',.94),(17,'Polish',.135)]:
                    # ApexBake wires these hidden clear coat pins in C++.
                    scalar(key,value,-360,825+132*(idx-16))
                # A localized cubemap is only sampled on glossy enamel and glass.
                env=node('TextureSampleParameterCube',-1590,-1010,texture=load('T_Horizon'),parameter_name='Environment',sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
                refl=node('ReflectionVectorWS',-1840,-1150)
                link(refl,env,'UVs')
                env=nearby(refl,env)
                edge=node('Fresnel',-1130,-1230,exponent=3.85)
                intensity=node('ComponentMask',-1464,-1560,r=False,g=True,b=False,a=False)
                link(beads,intensity,'')
                coating=add(add(edge,val(.079,-1104,-1487),-887,-1546),intensity,-679,-1574)
                highlight=mul(coating,scalar('Reflection',0.21,-888,-1395),-625,-1215)
                clamped=node('Clamp',-975,-970,min_default=0.0,max_default=7.5)
                link(env,clamped,'')
                end(mul(clamped,highlight,-309,-1002),'EMISSIVE_COLOR')
    lib.recompile_material(mat)
    assets.save_loaded_asset(mat,False)
    ue.log('APEX saved M_' + kind)

import re
selection=re.search(r'(?i)-ApexGraphs=([a-z0-9+]+)',ue.SystemLibrary.get_command_line())
chosen=selection.group(1).split('+') if selection else []
if not chosen or '-ApexTextures' in ue.SystemLibrary.get_command_line():
    textures()
for item in ['Streak','Sheet','Suit','Laminate','Wishbone','Pennant','Concrete','Glaze','Wake','Spin','Letter','Disc','Tyre','Visor','Crown','Meadow','Fan','Verge','Ballast','Barrier','Finish','Mask','Print','Foliage','Road','Light','Panel','Sky','Smoke','Paint']:
    if not chosen or item in chosen:
        graph(item)
ue.log('APEX MATERIALS READY')
