// Original cut-paper profiles in a 72 × 50 view box. Both the board and
// the unit lists draw the ink first, then the small cutouts in the paper.
const shape=(ink,cut="")=>({ink,cut});
const disc=(x,y,r)=>`M${x-r} ${y}a${r} ${r} 0 1 0 ${2*r} 0a${r} ${r} 0 1 0 -${2*r} 0Z`;
const dots=(r,...points)=>points.map(([x,y])=>disc(x,y,r)).join("");
const anchor="M33 15A7 7 0 1 1 39 15V19H50V24H39V40Q47 40 53 32L48 31 59 25 59 38 56 36Q52 44 36 48Q20 44 16 36L13 38 13 25 24 31 19 32Q25 40 33 40V24H22V19H33Z";
const wings="M2 18L23 21 27 26 8 24ZM8 27L27 29 30 34 15 32ZM70 18L49 21 45 26 64 24ZM64 27L45 29 42 34 57 32Z";
const pack="M15 12L22 14 20 26 12 24 13 15Z";
const rifle="M28 27L40 21 50 16 51 13 53 14 62 10 63 12 54 16 53 19 39 25 31 31Z";
const helm="M22 9Q24 2 30 2Q37 2 38 9L40 11 33 12 22 11Z";
const stride="M20 26L34 25 34 29 41 34 44 43 51 45 51 48 40 48 35 38 28 34 22 40 11 45 9 48 4 46 9 37 13 38 19 33Z";
const foot="M21 26H35L40 42 46 45 46 48 34 48 29 34 25 43 26 48 16 48 16 45 19 42Z";
const torso="M20 15L26 12 34 13 36 19 44 21 48 18 50 22 44 26 35 24 33 29 19 28Z";
const face="M26 9L36 9 37 13 35 13 34 16 30 16 26 13Z";
const strap="M23 15L25 14 30 24 29 27Z";
const drop="M3 19Q5 2 21 2Q37 3 39 19Q33 15 27 19Q21 15 15 19Q9 15 3 19ZM4 19L7 18 20 32 14 18 16 18 21 30 26 18 28 19 23 31 36 18 38 19 24 35 24 39 30 45 27 48 21 42 16 48 13 46 18 39 18 35Z";
const trooper="M43 16Q43 10 49 10Q54 10 55 16H57V18H53V23L58 26 66 22 68 25 59 31 54 30 54 34 61 43 66 44 66 47 56 47 49 38 43 46 37 47 37 43 41 42 44 34 39 32 41 23 45 22 45 18 41 18 41 16Z";
const tire=(x,r=6)=>disc(x,39,r);
const vehicleCut="M44 21H52L56 28H44ZM13 30H38V32H13Z"+dots(2.35,[15,39],[30,39],[55,39]);
const cab="M40 18H54L60 28 66 30 67 36H69V39H38V22Z";
const lorry="M5 15Q8 10 14 10H35Q39 10 39 15V37H5Z"+cab+tire(15)+tire(30)+tire(55);
const tread=(x,w)=>`M${x} 32h${w}l-4 9 -5 3h-${w-18}l-6 -3Z`;
const wheels=(x,n,space,r=2.6)=>Array.from({length:n},(_,i)=>disc(x+i*space,38,r)).join("");
const lightTrack="M6 29L10 25 48 25 56 30V34H6Z"+tread(7,49);
const heavyTrack="M3 28L10 23 53 23 63 29 64 34H3Z"+tread(4,59);
const fieldWheel=disc(28,36,11);
const hub=disc(28,36,4.8);
const caisson="M6 41L29 28 48 29 48 34 31 34 9 45H3V42Z"+fieldWheel;
const barrel="M25 22L30 20 32 15 38 13 40 17 60 7 61 5 66 4 68 9 64 12 62 11 43 21 45 29 31 31Z";
const chassis="M5 32H43V38H5Z"+tire(13)+tire(28)+tire(55)+cab;
const rails="M3 11L5 8 38 21 37 24ZM7 5L10 3 39 15 38 18ZM9 17L24 23 27 29 12 24Z";
const propFighter="M33 8Q36 -1 39 8L40 18 62 24Q68 26 65 32L40 29 38 39 46 43 46 46 36 45 26 46 26 43 34 39 32 29 7 32Q4 26 10 24L32 18Z";
const bomber="M32 9Q36 -4 40 9L40 17 68 24 69 30 40 28 39 40 50 42 49 46 36 45 23 46 22 42 33 40 32 28 3 30 4 24 32 17Z";
const engines=(xs,y=13)=>xs.map(x=>`M${x-3} ${y+2}q3 -5 6 0v15l-3 4 -3 -4Z`).join("");
const cockpit="M34 14L36 10 38 14V19H34Z";
const freighter="M3 31H9V27H58L59 30H70L64 41H9Z";
const bridge="M27 30V22H30V18H35V12H37V18H41V22H44V30Z";
const crane="M8 30V13H10L23 22V25L11 19V30ZM48 30V14H50L62 22V25L51 19V30Z";
const hull="M2 32L48 32 51 29 70 27 64 41 11 41Z";
const deck="M3 25H69L66 30H61L56 40H14L9 30H6Z";
const island="M38 25V16H42V11H44V5H46V11H52V16H57V25Z";
const wake="M7 44H61L55 46H12Z";
const portHoles="M12 35H56V37H12Z";
const turret=(x,y,sign=1)=>`M${x} ${y}h${7*sign}v-2l${9*sign} -3v3l${-7*sign} 3v4h${-10*sign}v-3Z`;
const tower="M22 33V27H28V17H32V13H36V6H38V14H42V19H45V32Z";
const bridgeLight="M30 18H40V20H30Z";
const sub="M3 27Q22 24 36 25Q64 23 68 30Q68 37 42 38L12 35Z";
const dock="M9 20V36H63V20H70V41H2V20ZM6 45H66V48H6Z";
const jib="M4 12L32 5H42L67 13V18H41V33H33V18H4ZM54 17H57V23H60V27H52V23H54Z";
const floor="M6 43H66V47H6Z";
const factory="M5 42V25L22 16V25L38 16V25L54 16V25H65V42Z"+floor;
const pipe=x=>`M${x} 27l1 -22h7l1 22Z`;
const windows="M12 30H21V35H12ZM30 30H39V35H30ZM48 30H57V35H48Z";
const baseHull="M11 24L61 24 56 33H17Z";
const steps="M6 38H66V42H6ZM14 45H58V48H14Z";
const fighterMark="M36 2L40 16 57 23V27L39 24 38 34 45 37V40L36 39 27 40V37L34 34 33 24 15 27V23L32 16Z";

export const silhouettes={
    militia:shape("M26 7L29 4 36 4 37 7 42 10 25 10Z"+face+torso+foot+
        "M20 29L27 28 24 36 15 35ZM39 32L42 24 49 12 52 12 56 3 58 4 54 14 54 16 46 30 44 35Z",strap),
    infantry:shape(helm+face+pack+torso+stride+rifle,strap),
    airborne_infantry:shape(drop+trooper,"M8 13Q10 6 17 6L13 13ZM20 13L21 5 23 13ZM25 6Q33 8 34 13H30Z"),
    elite_airborne_infantry:shape(drop+trooper+"M43 8L49 1 55 8 49 5ZM52 29L67 13 69 14 66 20 55 33Z",
        "M20 4L22 8 27 8 23 11 24 16 20 13 16 16 17 11 13 8 18 8Z"),
    marine:shape(anchor+wings+"M5 7H19L25 11 12 11ZM47 11L53 7H67L60 11Z",disc(36,9,3)),
    mountain_infantry:shape("M2 44L21 13 30 26 45 4 70 44Z",
        "M12 35L21 20 27 30 20 27 18 33ZM31 32L45 12 59 35 49 29 44 33 39 25Z"),
    colonial_infantry:shape("M18 12Q21 3 28 3L30 1 32 3Q39 5 41 12L45 14 17 15Z"+
        face+torso+foot+"M40 37L45 20 46 6 49 6 51 24 48 36Z", "M21 29H30V32H21Z"),
    foreign_legion:shape("M20 4H37L38 9 43 11 38 12 33 11 28 17 23 13 16 20Z"+
        pack+face+torso+stride+rifle,"M23 7H37V9H23Z"+strap),
    gurkha:shape("M18 11L23 8 26 3 35 4 38 9 45 11 36 13 21 13Z"+face+torso+stride+
        "M45 21L51 16Q60 3 68 6L65 15 55 18 49 25Z",strap),
    cavalry:shape("M3 26Q11 17 24 21L32 16 39 19 45 12 53 9 54 5 57 10 67 18 65 24 57 22 53 20 50 29 57 32 62 41 57 42 53 36 47 35 51 46 46 47 39 34 25 34 20 40 23 46 18 47 14 40 17 33 10 42 4 44 3 41 10 35 13 26 5 33 2 32Z"+
        "M24 16L29 10 27 5 31 2 37 4 37 9 34 10 36 14 43 15 55 2 57 3 46 18 36 20 34 28H23Z",
        "M26 23L36 24 33 33H30Z"+disc(58,15,1.4)),
    motorized_infantry:shape(lorry,vehicleCut+"M9 16H35V19H9Z"),
    mechanized_infantry:shape("M3 17L36 17 42 26 41 33 6 33Z"+tread(3,42)+cab+tire(56),
        "M45 22H51L55 28H45Z"+wheels(12,4,8,2.5)+disc(56,39,2.4)),
    advanced_mechanized_infantry:shape("M5 20H41L50 29 57 32H8ZM19 20V13H33V20ZM28 13L50 9 51 12 31 17Z"+
        tread(5,54)+tire(61),"M41 24H48L51 28H43Z"+wheels(15,5,8)+disc(61,39,2.4)),
    panzergrenadier:shape("M3 16L29 22 44 16 54 25 66 28 65 32 53 34H9ZM32 19V11H44V15H55V18H41Z"+
        disc(19,14,4)+tread(3,46)+tire(56),wheels(13,4,9)+disc(56,39,2.4)+"M24 25H33V28H24Z"),
    tank_destroyer:shape(lightTrack+"M9 27L17 15 39 14 47 26ZM31 20L66 9 69 14 35 24Z",
        wheels(17,5,7)+"M14 28H41V30H14Z"),
    light_armor:shape(lightTrack+"M16 25Q16 15 23 13H33Q39 14 40 22V25ZM32 17H61V21H32ZM20 14V10H27V14Z",
        wheels(17,4,9,3.6)),
    medium_armor:shape(heavyTrack+"M16 25L20 13 36 12 45 18 46 24ZM36 15H69V20H36ZM24 13V9H32V13Z",
        wheels(15,5,9,3.2)+"M12 27H47V29H12Z"),
    t_34:shape("M3 32L17 21H43L61 32Z"+tread(4,56)+"M17 23L24 12 37 10 47 14 49 20 44 24ZM41 13L69 10 70 14 44 18Z",
        wheels(15,5,8.7,3.7)+"M23 19L27 14H33L29 19Z"),
    heavy_armor:shape(heavyTrack+"M12 24V14L19 10H37L48 16V24ZM30 12V7H38V14ZM40 14H70V20H40ZM7 22V16H13V22Z",
        wheels(13,6,8,2.8)+"M14 28H55V30H14Z"),
    tiger_i:shape("M2 28L6 22H60L64 33H3Z"+tread(4,60)+"M11 23V13H20V9H44V13H49V24ZM23 10V5H32V10ZM39 12H65V10H70V18H65V16H39Z",
        wheels(14,6,7.8,3.3)+"M10 27H56V30H10ZM27 12H32V20H27ZM25 14H34V18H25Z"),
    artillery:shape(caisson+barrel,hub),
    self_propelled_artillery:shape(lightTrack+"M10 27L13 16H33L45 24 40 27ZM27 18L58 4 61 8 34 22Z",wheels(17,5,7)),
    advanced_artillery:shape("M4 38L27 29 54 34 52 39 26 35 5 43Z"+fieldWheel+
        "M19 24L44 10 47 18 28 31ZM38 16L66 4 68 9 43 21ZM19 24V15H25V24Z"+disc(47,39,7),
        hub+disc(47,39,3)),
    advanced_self_propelled_artillery:shape(heavyTrack+"M9 27V12H33L45 17 49 25ZM26 16L63 3 67 8 38 19Z",
        wheels(14,6,8)+"M15 16H25V19H15Z"),
    katyusha_rocket_artillery:shape(rails+chassis+"M22 22V34H38L34 18ZM11 8L3 5V1L14 4Z",vehicleCut),
    anti_aircraft_artillery:shape("M5 40H67V45H5ZM25 40L29 23H43L48 40ZM27 26L9 5 13 2 29 20ZM37 28L56 3 60 6 44 29ZM31 25L33 3H38L37 25Z"+
        disc(17,37,6)+disc(55,37,6),disc(36,31,3)),

    fighter:shape(propFighter,cockpit),
    jet_fighter:shape("M36 1Q40 5 41 18L65 36 65 40 41 32 41 38 49 44 48 48 36 44 24 48 23 44 31 38 31 32 7 40 7 36 31 18Q32 5 36 1Z",cockpit),
    tactical_bomber:shape("M36 2Q42 3 41 18L52 21 67 14 67 22 55 33 40 28 39 39 48 43 48 46 36 45 24 46 24 43 33 39 32 28 17 33 5 22 5 14 20 21 31 18Q30 3 36 2Z",cockpit),
    medium_bomber:shape(bomber+engines([21,51]),cockpit),
    strategic_bomber:shape(bomber+engines([12,23,49,60],12),"M34 9H38V15H34Z"),
    heavy_strategic_bomber:shape("M31 42V8L36 2 41 8V42ZM2 15L70 15V30H2ZM15 39H57V44H15ZM14 33H19V48H14ZM53 33H58V48H53Z"+
        engines([10,22,50,62],9),"M5 25H26V27H5ZM46 25H67V27H46Z"+cockpit),
    b_29:shape("M31 9L36 1 41 9 41 14 70 22 70 27 40 26 39 38 52 42 52 46 36 44 20 46 20 42 33 38 32 26 2 27 2 22 31 14Z"+
        engines([12,23,49,60],10),"M32 11L36 8 40 11 36 14Z M34 30H38V36H34Z"),
    seaplane:shape("M7 18H23L29 11Q31 7 38 7H43V10L58 14 67 20 62 26 28 26 16 23 4 22 3 8 9 9ZM18 16L31 2H40L31 17ZM27 25H32L35 36H30ZM47 25H52L50 36H45ZM15 36H59L65 32Q64 42 56 42H23Z",
        "M43 15H52L57 19H43Z"),
    air_transport:shape("M31 10Q36 -2 41 10V16L65 22 66 29 41 28 39 39 51 41 51 46 36 44 21 46 21 41 33 39 31 28 6 29 7 22 31 16Z"+
        engines([20,52],12),"M34 14H38V27H34ZM29 18H43V22H29Z"),
    heavy_air_transport:shape("M30 8Q36 -2 42 8V17L70 18 69 30 41 28 40 37 53 39V46H19V39L32 37 31 28 3 30 2 18 30 17Z"+
        engines([11,22,50,61],12),"M34 12H38V29H34ZM27 18H45V23H27Z"),
    strategic_rocket:shape("M15 38L18 24 25 23Q42 3 62 3Q58 21 38 33L36 41 22 47 24 37ZM13 35L5 43 12 42 11 48 20 40Z",disc(42,19,4)),

    torpedo_boat_destroyer:shape("M7 30L59 29 66 26 61 40H16ZM24 30V21H32V15H34V21H40V30ZM45 31V25H52V30ZM14 30V23H19V30Z"+wake),
    destroyer:shape(hull+wake+"M20 32V22H25V32ZM30 32V21H36V32ZM39 32V17H45V22H50V32ZM41 17V9H43V17Z"+turret(52,26)),
    coastal_defense_ship:shape("M6 30H66L61 41H12Z"+bridge+turret(46,25)+turret(23,25,-1)+wake,portHoles),
    light_cruiser:shape(hull+wake+bridge+turret(17,27,-1)+turret(48,25)+"M21 30V18H26V30Z",bridgeLight),
    heavy_cruiser:shape(hull+wake+bridge+turret(16,27,-1)+turret(47,25)+turret(53,29)+
        "M17 32V18H22V32ZM24 32V16H28V32ZM36 16V7H39V16Z",portHoles),
    battlecruiser:shape(hull+wake+tower+turret(16,26,-1)+turret(46,24)+turret(52,29)+
        "M18 32V12H20V32ZM24 32V16H27V32ZM47 31V17H51V31Z",bridgeLight),
    battleship:shape(hull+wake+tower+turret(17,27,-1)+turret(24,23,-1)+turret(43,23)+turret(52,27)+
        "M19 26V15H23V26ZM43 23V11H46V23ZM30 11H42V14H30Z",portHoles+bridgeLight),
    heavy_battleship:shape("M2 28H70L65 41H9Z"+tower+turret(17,24,-1)+turret(25,18,-1)+turret(46,18)+turret(55,24)+
        "M18 28V20H52V28ZM25 19V10H30V19ZM32 7H42V12H32ZM42 17V10H46V19Z"+wake,bridgeLight+"M10 33H61V36H10Z"),
    light_carrier:shape("M8 25H65L62 30H56L53 40H19L14 30H9ZM32 25V17H39V10H41V17H47V25Z"+wake,"M17 28H54V30H17Z"),
    fleet_carrier:shape(deck+island+wake+"M9 21H18L20 13H23L25 20H33V23H9Z",portHoles),
    heavy_fleet_carrier:shape("M1 21H70V28L65 29 61 42H11L6 29H1Z"+island+wake+
        "M5 18H15L17 8H20L23 18H33V22H5Z","M5 24H66V27H5ZM15 35H57V37H15Z"),
    coastal_submarine:shape("M10 28Q35 23 61 28Q55 39 34 39L16 35 10 39ZM28 30V20H37V29ZM8 28V21H13V30Z"+wake),
    submarine:shape(sub+"M28 26V17H39V26ZM35 19V10H41V13H38V19ZM3 31V20H8L14 31 8 39H4ZM44 27V22H55V25H48V27Z"+wake),
    advanced_submarine:shape("M3 29Q14 26 45 23Q61 22 69 30Q65 40 46 39L14 35 6 41V33ZM22 27L26 14H33L35 27ZM30 14V8H33V16ZM8 30L6 19H11L16 28Z"+wake,
        "M17 30L52 28 56 31 17 33Z"),
    naval_transport:shape(freighter+bridge+crane+wake,"M14 34H56V37H14Z"),
    attack_naval_transport:shape("M2 28H63V20H68V42H12ZM11 29V16H21V22H28V29ZM17 16V7H19V16ZM33 28V20H45V28ZM46 28V19H59V28Z"+wake,
        "M35 31L49 31 49 28 58 33 49 39 49 36H35Z"),

    minor_factory:shape(factory+pipe(55),windows),
    medium_factory:shape(factory+pipe(42)+pipe(55),windows),
    major_factory:shape(factory+pipe(29)+pipe(42)+pipe(55),windows),
    airbase:shape(fighterMark+floor),
    seaplane_base:shape(fighterMark+"M7 44Q14 39 21 44T35 44T49 44T65 44V48H7Z"),
    submarine_base:shape(sub+"M29 25V15H40V25ZM25 10H47V14H25ZM8 12L18 6H54L64 12V39H59V14H13V39H8Z"+floor,portHoles),
    minor_port:shape(anchor,disc(36,9,3)),
    major_port:shape(anchor+"M3 3H21L15 14 3 14ZM69 3H51L57 14 69 14Z",disc(36,9,3)),
    minor_dockyard:shape(dock+baseHull+bridge),
    major_dockyard:shape(dock+baseHull+bridge+turret(46,18)+turret(25,18,-1)+"M28 10H44V13H28Z",bridgeLight),
    minor_shipyard:shape(jib+dock,"M10 13L30 9V13ZM43 10L59 14H43Z"),
    major_shipyard:shape(jib+baseHull+steps,"M10 13L30 9V13ZM43 10L59 14H43Z"),
    fortification:shape("M4 36L11 18 19 13H53L61 18 68 36V40H4Z"+floor,"M17 22H55V28H17Z"),
    coastal_artillery:shape("M4 40L9 30 22 26 24 20 44 18 50 28 61 32 66 40Z"+floor+
        "M34 21L63 5 66 9 39 25ZM27 20L53 3 56 6 31 24Z","M22 32H42V35H22Z"),
    railroad:shape("M26 4H33L18 47H6ZM39 4H46L66 47H54ZM18 11H54V15H18ZM11 21H61V27H11ZM4 35H68V42H4Z"),
};
