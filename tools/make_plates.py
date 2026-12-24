"""The local codes of number plates for the places of the tour, written into data/plates.txt.

Usage: python tools/make_plates.py [TABLES]

The codes of each place are chosen by hand below (the place's own, those of its neighbours, the big towns of the
country). TABLES is a folder with the Wikidata (CC0) tables codes.tsv, coords.tsv and lands.tsv; if given, every
hand-written code of the countries Wikidata knows well is looked up there and the unknown ones are printed, so that
a slip of the pen shows. No network.
"""
import collections
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(HERE, '..', 'data')
BEGIN = '# BEGIN codes (written by tools/make_plates.py, do not edit by hand)'
END = '# END codes'

# COUNTRY: (big towns, {PLACE: 'own,own | neighbour neighbour ...'}). A code may carry a weight of its own (CODE*3).
CODES = {
    'GERMANY': ('B*4 HH*2 M*2 K F S D L H', {
        'AUTOBAHN': 'ES | GP WN AA S LB', 'BAVARIA': 'TÖL | WOR WM MB GAP STA M', 'BERLIN': 'B | P LDS BAR OHV TF PM',
        'BLACK_FOREST': 'FR | VS EM OG WT RW LÖ', 'BREMEN': 'HB | OHZ VER DH DEL OL', 'COLOGNE': 'K | BM LEV GL SU BN NE',
        'HAMBURG': 'HH | PI OD WL SE STD', 'HARZ': 'HZ,GS | NDH OHA WF SGH', 'LUNEBURG_HEATH': 'HK | LG WL ROW UE CE',
        'MUNICH': 'M | FS EBE DAH STA FFB ED', 'NECKAR_VALLEY': 'HD | HN MOS MA HP SNH', 'NORDSCHLEIFE': 'AW | MYK DAU COC EU',
        'NORTH_FRISIA': 'NF | SL HEI FL RD', 'RHINE_VALLEY': 'SIM,KO | MZ KH MYK EMS', 'ROMANTIC_ROAD': 'AN | DON NEA WÜ TBB AA',
        'RUGEN': 'VR,RÜG | HST GMN NVP HGW', 'SAAR_LOOP': 'MZG | SLS TR SAB NK SB', 'SAXON_SWITZERLAND': 'PIR | DD BZ FTL DW',
        'SPREEWALD': 'LDS,OSL | SPN LN CB KW', 'SWABIAN_ALB': 'RT | TÜ BL SIG UL ES', 'THURINGIAN_FOREST': 'EA,WAK | GTH SM UH SLZ'}),
    'AUSTRIA': ('W*4 G L S I K', {
        'GROSSGLOCKNER': 'ZE | SP LZ JO', 'SALZKAMMERGUT': 'GM | SL VB LI BR', 'VIENNA': 'W | MD KO BN TU'}),
    'SWITZERLAND': ('ZH*3 BE*2 VD GE AG SG LU BS', {
        'FURKA_PASS': 'UR,VS | BE TI OW', 'LAVAUX': 'VD | GE FR VS NE', 'SWISS_ALPS': 'BE | VS OW LU'}),
    'LIECHTENSTEIN': ('FL', {}),
    'ITALY': ('RM*3 MI*3 NA TO BS BA', {
        'ABRUZZO': 'TE,AQ | PE RI CH', 'ALBEROBELLO': 'BA | BR TA', 'AMALFI': 'SA | NA AV', 'AOSTA': 'AO | TO BI',
        'BASILICATA': 'MT | BA PZ TA', 'CALABRIA': 'VV | RC CZ CS', 'CINQUE_TERRE': 'SP | GE MS', 'DOLOMITES': 'TN | BZ BL',
        'EMILIA': 'BO | MO FE RA', 'FLORENCE': 'FI | PO PT AR SI', 'FRIULI': 'TS | GO UD PN', 'LAKE_COMO': 'CO,LC | MI SO MB VA',
        'MARCHE': 'AN | PU MC', 'MOLISE': 'CB | IS CE FG', 'NAPLES': 'NA | CE SA AV', 'PIEDMONT': 'CN | AT TO AL',
        'PISA': 'PI | LI LU FI', 'ROME': 'RM | VT RI LT FR', 'SARDINIA': 'NU | SS OR CA OT', 'SICILY': 'EN | PA CL CT ME',
        'STELVIO': 'SO | BZ BS', 'TUSCANY': 'SI | FI AR GR', 'UMBRIA': 'PG | TR AN AR', 'VENICE': 'VE | TV PD',
        'VIA_APPIA': 'RM | LT FR'}),
    'FRANCE': ('75*3 13 69 59 31 33 44 92 78', {
        'ALPE_D_HUEZ': '38 | 73 05', 'BRITTANY': '22 | 29 56 35', 'BURGUNDY': '21 | 71 89 58', 'CAMARGUE': '13 | 30 34',
        'CARCASSONNE': '11 | 31 66 34 81', 'CHAMONIX': '74 | 73 01', 'CHAMPAGNE': '51 | 02 08 10',
        'COL_DE_TURINI': '06 | 83', 'CORSICA': '2B,2A | 13', 'COTE_D_AZUR': '06 | 83 13', 'DUNE_OF_PILAT': '33 | 40 47',
        'LOIRE_VALLEY': '37 | 41 49 45', 'MONT_SAINT_MICHEL': '50 | 35 14', 'NORMANDY': '14 | 50 61 76 27',
        'OPAL_COAST': '62 | 59 80', 'PARIS': '75 | 92 93 94 78 91', 'PONT_DU_GARD': '30 | 84 13 34', 'VERDON': '04 | 83 06'}),
    'POLAND': ('WA WE WI WX PO KR DW GD LU LZ', {
        'KRAKOW': 'KR | KRA KWI KMY', 'MALBORK': 'GMB | GD GTC GSZ', 'MASURIA': 'NMR | NGI NPI NKE NOL',
        'TATRA': 'KTT | KNT KNS KR'}),
    'CZECHIA': ('A*3 S*2 B T P U', {'BOHEMIA': 'C | S P U', 'PRAGUE': 'A | S'}),
    'SLOVAKIA': ('BA*3 KE PO ZA NR BB TT', {'SPIS': 'SN,LE | PP KE PO'}),
    'SLOVENIA': ('LJ*3 MB CE KP NM', {'LAKE_BLED': 'KR | LJ GO'}),
    'CROATIA': ('ZG*4 ST RI OS VŽ PU', {'DALMATIA': 'ST | ŠI DU ZD MA'}),
    'SERBIA': ('BG*4 NS NI KG SU', {'IRON_GATES': 'BO | NG PO ZA'}),
    'MONTENEGRO': ('PG*3 NK BR', {'KOTOR': 'KO | TV HN BD CT'}),
    'KOSOVO': ('01*3 02 04 05 06', {'KOSOVO': '03 | 01 07'}),
    'NORTH MACEDONIA': ('SK*3 BT KU TE', {'LAKE_OHRID': 'OH | SU BT KI'}),
    'GREECE': ('YZ*2 YX ZM IK NI*2 AX', {
        'ATHENS': 'YZ,ZM,IK,YX | NI', 'METEORA': 'TK | KB PI', 'PELOPONNESE': 'TP | AP KM KP', 'SANTORINI': 'EM | YZ'}),
    'BULGARIA': ('CB*3 C PB*2 B A', {'ROSE_VALLEY': 'CT | PB EB'}),
    'ROMANIA': ('B*4 CJ TM IS CT DJ', {
        'DANUBE_DELTA': 'TL | CT GL BR', 'TRANSFAGARASAN': 'SB,AG | BV VL', 'TRANSYLVANIA': 'BV | SB MS CJ HR'}),
    'NORWAY': ('DK DL DN DP', {
        'ATLANTIC_ROAD': 'UX,UY,UR | US UN', 'BERGEN': 'SN,SP,SR | SU TV', 'LOFOTEN': 'YT,YY | YU YV', 'NORTH_CAPE': 'ZX | ZT ZS',
        'PULPIT_ROCK': 'RE,RF | RH SC', 'SVALBARD_ARCTIC': 'ZN', 'TROLLSTIGEN': 'UR,US | UE UN'}),
    'ENGLAND': ('LA LB LD LF LM BD MA YA WM', {
        'CORNWALL': 'WK,WL | WA WM', 'COTSWOLDS': 'WP,VA | OU OV VX', 'HADRIANS_WALL': 'NA,NC | PX NK',
        'IRONBRIDGE': 'DL,DX | BV VO DA', 'LAKE_DISTRICT': 'PX,PU | PF PN', 'LONDON': 'LA,LB,LD,LF,LM,LS | KX EA GU',
        'NORFOLK_BROADS': 'AO,AU | EF AY', 'PEAK_DISTRICT': 'FD,FE | YN MK DE', 'STONEHENGE': 'WU,WV | HF HJ',
        'YORKSHIRE_DALES': 'YC,YD | PN YA'}),
    'SCOTLAND': ('SA SB SD SF SK SL SP SV', {
        'APPLECROSS': 'SX,SY | SV SP', 'EDINBURGH': 'SK,SL,SM | SP SF', 'GLENCOE': 'SB,SC | SX SF', 'ISLE_OF_SKYE': 'SX,SY | SF SV'}),
    'WALES': ('CA CE CP CF', {'SNOWDONIA': 'CX,CY | CU DK'}),
    'NORTHERN IRELAND': ('AZ*2 XZ IB GZ', {'CAUSEWAY_COAST': 'IW,UI | YZ KZ IA'}),
    'IRELAND': ('D*4 C*2 G L', {'CONNEMARA': 'G | MO CE', 'DUBLIN': 'D | KE WW MH', 'WILD_ATLANTIC': 'KY | CE C L'}),
    'TURKEY': ('34*4 06*2 35 16 07 01', {
        'ANKARA': '06 | 71 18', 'CAPPADOCIA': '50 | 38 68 51', 'EPHESUS': '35 | 09', 'GOBEKLI_TEPE': '63 | 21 27 02',
        'ISTANBUL': '34 | 41 59', 'KONYA': '42 | 70 68', 'LAKE_VAN': '65 | 13 04', 'LYCIAN_COAST': '07,48 | 15',
        'MARDIN': '47 | 21 73 56', 'NEMRUT': '02 | 44 63', 'PAMUKKALE': '20 | 09 48', 'SUMELA': '61 | 53 28 29'}),
    'RUSSIA': ('77*3 777 799 99 78 50 750', {
        'ARKHANGELSK': '29 | 35 11', 'BASHKORTOSTAN': '02,102,702 | 74 16', 'CHUKOTKA': '87 | 49', 'CHUYSKY': '04 | 22 154',
        'DAGESTAN': '05 | 26 15', 'ELBRUS': '07 | 26 09 15', 'GOLDEN_RING': '33,76 | 44 37 50', 'KALININGRAD': '39,91 | 78',
        'KAMCHATKA': '41 | 49', 'KARELIA': '10 | 78 47', 'KAZAN': '16,116,716 | 21 12 73', 'KHABAROVSK': '27 | 25 79',
        'LAKE_BAIKAL': '38,03 | 75', 'MANPUPUNER': '11 | 59', 'MOSCOW': '77,777,799,97,99,197 | 50 150 750 790',
        'MURMANSK': '51 | 10', 'NOVOSIBIRSK': '54,154 | 22 70', 'PRIMORSKY': '25,125 | 27', 'ROAD_OF_BONES': '14,49 | 27',
        'SAKHALIN': '65 | 27', 'SIBERIA': '24,124 | 19 38', 'SOCHI': '23,123,93 | 01', 'ST_PETERSBURG': '78,178,98,198 | 47 147',
        'TOMSK': '70 | 54 42', 'TUVA': '17 | 19 24', 'URAL': '66,96,196 | 74 45', 'VOLGA_DELTA': '30 | 08 34',
        'VOLGOGRAD': '34,134 | 30 64', 'YAKUTIA': '14 | 28 38'}),
    'UKRAINE': ('AA*3 KA BH AE BC', {
        'CARPATHIANS_UA': 'AO,KO | AT BC', 'KYIV': 'AA,KA | AI KI', 'SUNFLOWER_STEPPE': 'BI,HI | AX CB'}),
    'BELARUS': ('7*3 5 4 2', {'BELOVEZHSKAYA': '1 | 4'}),
    'KAZAKHSTAN': ('02*3 01*2 13', {
        'ASTANA': '01 | 03', 'BAIKONUR': '11 | 04', 'CHARYN': '05 | 02', 'KAZAKH_STEPPE': '09 | 01 14',
        'MANGYSTAU': '12 | 06'}),
    'KYRGYZSTAN': ('01*3 02 06', {'TIAN_SHAN': '09,05 | 08 01'}),
    'UZBEKISTAN': ('01*3 10 40 60', {'BUKHARA': '80 | 85 30', 'SAMARKAND': '30 | 25 75'}),
    'TAJIKISTAN': ('01*3 02', {'PAMIR_HIGHWAY': '04 | 01'}),
    'TURKMENISTAN': ('AG*3 MR LB DZ', {'DARVAZA': 'AH | AG DZ'}),
    'AZERBAIJAN': ('10 90 77 99', {'CASPIAN': '10,90 | 50 42'}),
    'ALGERIA': ('16*3 31 25', {'ALGIERS': '16 | 09 35 42', 'MZAB': '47 | 30 03', 'TASSILI': '33 | 11 30'}),
    'MOROCCO': ('6*3 1 15 26', {
        'CASABLANCA': '6,7,8 | 1 2', 'CHEFCHAOUEN': '43 | 44 40', 'ESSAOUIRA': '32 | 26 54', 'FEZ': '15 | 17 20',
        'HIGH_ATLAS': '29 | 38 26', 'MARRAKECH': '26 | 29 31', 'SAHARA_DUNES': '25 | 39 38'}),
    'IRAN': ('۱۱*2 ۲۲ ۳۳ ۴۴', {
        'GILAN': '۴۶,۵۶ | ۸۷ ۷۹', 'ISFAHAN': '۱۳,۲۳,۵۳ | ۷۱', 'PERSEPOLIS': '۶۳,۷۳ | ۹۳ ۸۳',
        'TEHRAN': '۱۱,۲۲,۳۳,۴۴ | ۲۱ ۳۸', 'YAZD': '۵۴,۶۴ | ۶۵'}),
    'IRAQ': ('11*3 21 22', {'MESOPOTAMIA': '27 | 21 25'}),
    'LEBANON': ('B*3 G Y S T', {'BEIRUT': 'B | G Y', 'CEDARS': 'T | B G'}),
    'INDIA': ('DL3C MH02 KA01 TN07 UP32', {
        'AGRA': 'UP80 | UP83 UP85', 'ANDAMAN': 'AN01', 'ANDHRA_PRADESH': 'AP31 | AP30 AP35', 'ARUNACHAL': 'AR04 | AR01',
        'ASSAM': 'AS06,AS03 | AS01', 'BIHAR': 'BR02 | BR01', 'CHANDIGARH': 'CH01 | PB65 HR03',
        'CHHATTISGARH': 'CG17 | CG04', 'DARJEELING': 'WB76 | WB74 SK01', 'DELHI': 'DL1C,DL3C,DL4C,DL8C | HR26 UP16',
        'GOA': 'GA01,GA03,GA07,GA08 | MH07 KA22', 'GUJARAT': 'GJ12 | GJ01 GJ03', 'HAMPI': 'KA35 | KA37 KA36',
        'HARYANA': 'HR07 | HR65 HR05', 'JAIPUR': 'RJ14,RJ45 | RJ29 RJ02', 'JHARKHAND': 'JH01 | JH05',
        'KASHMIR': 'JK01 | JK04 JK05', 'KERALA': 'KL04 | KL05 KL07', 'KOLKATA': 'WB02,WB06 | WB20 WB26',
        'LADAKH': 'LA02 | LA01', 'MADHYA_PRADESH': 'MP16 | MP35 MP09', 'MANALI': 'HP58 | HP34 HP66',
        'MANIPUR': 'MN01,MN04', 'MEGHALAYA': 'ML05 | ML04', 'MIZORAM': 'MZ01', 'MUMBAI': 'MH01,MH02,MH03,MH47 | MH04 MH43',
        'NAGALAND': 'NL01 | NL07', 'ODISHA': 'OD13 | OD02', 'PUDUCHERRY': 'PY01 | TN32 TN31', 'PUNJAB': 'PB02 | PB08 PB46',
        'RAJASTHAN': 'RJ19 | RJ14 RJ27', 'SIKKIM': 'SK01 | WB74', 'SPITI': 'HP41 | HP25', 'TAMIL_NADU': 'TN58,TN59 | TN64',
        'TELANGANA': 'TG09,TG10 | TG07', 'TRIPURA': 'TR01', 'UTTARAKHAND': 'UK07,UK14 | UK08', 'VARANASI': 'UP65 | UP67 UP61'}),
    'PAKISTAN': ('LE*3 LZ ICT', {
        'ISLAMABAD': 'ICT | RIA LE', 'KARAKORAM': 'GLT,HNZ | ICT', 'LAHORE': 'LE,LEA,LEB,LEC,LED | FDA GAA'}),
    'AFGHANISTAN': ('KBL*3 HRT', {'BAND_E_AMIR': 'BMN | KBL', 'BAMIYAN_VALLEY': 'BMN | KBL'}),
    'BANGLADESH': ('ঢাকা*3 চট্টগ্রাম', {'SUNDARBANS': 'খুলনা | যশোর ঢাকা'}),
    'NEPAL': ('बा*3 ग लु', {'HIMALAYA': 'ग | बा', 'KATHMANDU_VALLEY': 'बा | ग ना'}),
    'SRI LANKA': ('WP*4 CP SP NW', {'COLOMBO': 'WP | SP', 'SIGIRIYA': 'CP,NC | NW WP', 'SRI_LANKA': 'SP | WP'}),
    'CHINA': ('京A 沪A 粤A 川A 浙A 苏A', {
        'ANHUI_VILLAGES': '皖J | 皖A 浙A', 'BAMBOO_SEA': '川Q | 川A 川E', 'BEIJING': '京A,京N,京Q | 冀R 津A',
        'CHONGQING': '渝A,渝B | 渝C 川A', 'FUJIAN': '闽F | 闽D 闽E', 'GREAT_WALL': '冀H | 京A 京N', 'GUANGDONG': '粤A | 粤E 粤S',
        'GUILIN': '桂C | 桂A 桂B', 'GUIZHOU': '贵G | 贵A', 'GUOLIANG': '豫G | 豫A 晋E', 'HAINAN': '琼B | 琼A',
        'HARBIN': '黑A | 黑E', 'HUANGSHAN': '皖J | 皖A 浙A', 'HUBEI': '鄂A | 鄂F', 'INNER_MONGOLIA': '蒙E | 蒙A',
        'JIANGSU': '苏E | 苏B 沪A', 'JIANGXI': '赣E | 赣A 皖J', 'JILIN': '吉F | 吉H 吉A', 'LHASA': '藏A | 藏C',
        'LIAONING': '辽L | 辽A 辽H', 'NINGXIA': '宁E | 宁A', 'QINGHAI': '青A | 青C', 'SHAANXI': '陕A | 陕D',
        'SHANDONG': '鲁J | 鲁A 鲁H', 'SHANGHAI': '沪A,沪B,沪C,沪D | 苏E 浙F', 'SHANXI': '晋K | 晋A', 'TIANJIN': '津A,津N | 京A 冀B',
        'TIANMEN': '湘G | 湘A', 'TIBET': '藏D,藏A | 藏C', 'XINJIANG': '新Q | 新A', 'YUNNAN': '云A | 云F',
        'ZHANGJIAJIE': '湘G | 湘J 鄂Q', 'ZHANGYE': '甘G | 甘A 甘F', 'ZHEJIANG': '浙A | 浙D 沪A'}),
    'JAPAN': ('品川*2 横浜 大阪 名古屋 福岡 札幌', {
        'AOMORI': '青森 | 八戸 弘前', 'ASO': '熊本 | 大分', 'BEPPU': '大分 | 北九州 熊本', 'CHUREITO': '富士山 | 山梨',
        'FURANO': '旭川 | 札幌 帯広', 'HAKONE': '湘南,相模 | 沼津 伊豆', 'HIMEJI': '姫路 | 神戸', 'HIRAIZUMI': '平泉 | 岩手 仙台',
        'HITACHI_SEASIDE': '水戸 | 土浦', 'IROHAZAKA': '宇都宮 | とちぎ 群馬', 'IZUMO': '出雲 | 島根', 'KANAZAWA': '金沢 | 石川 富山',
        'KURASHIKI': '倉敷 | 岡山', 'KYOTO': '京都 | 滋賀 大阪', 'LAKE_BIWA': '滋賀 | 京都', 'MATSUSHIMA': '仙台 | 宮城',
        'MIYAJIMA': '広島 | 山口', 'MOUNT_FUJI': '富士山 | 沼津 山梨', 'NACHI': '和歌山 | 三重', 'NAGANO': '松本 | 長野 諏訪',
        'NAGASAKI': '長崎 | 佐世保 佐賀', 'OKINAWA': '沖縄', 'OSAKA': '大阪,なにわ,和泉 | 神戸 奈良', 'OUCHI_JUKU': '会津 | 福島 郡山',
        'SAKURAJIMA': '鹿児島 | 宮崎', 'SHIMANAMI': '愛媛 | 福山 尾道', 'SHIMANTO': '高知 | 愛媛', 'SHIRAKAWA_GO': '飛騨 | 岐阜 富山',
        'TAKACHIHO': '宮崎 | 熊本 大分', 'TOKYO': '品川,足立,練馬 | 多摩 横浜 大宮', 'TOTTORI_DUNES': '鳥取 | 岡山 姫路'}),
    'NORTH KOREA': ('평양', {'KUMGANG': '강원 | 평양'}),
    'MONGOLIA': ('УБ', {
        'GOBI': 'ӨМ | УБ ДГ', 'MONGOLIAN_STEPPE': 'АР | УБ ӨВ', 'TSONJIN_BOLDOG': 'ТӨ | УБ'}),
    'VIETNAM': ('29 30 51 15 43', {
        'BA_NA_HILLS': '43 | 92 75', 'HAI_VAN_PASS': '75,43 | 92', 'HANOI': '29,30 | 99 88', 'HA_GIANG': '23 | 22 24',
        'HA_LONG_BAY': '14 | 15', 'HOI_AN': '92 | 43', 'MEKONG_DELTA': '65 | 64 95', 'SAIGON': '51,50,59 | 61 60',
        'SAPA': '24 | 29 25'}),
    'CAMBODIA': ('ភ្នំពេញ', {'ANGKOR': 'សៀមរាប | ភ្នំពេញ', 'PHNOM_PENH': 'ភ្នំពេញ | កណ្ដាល'}),
    'MYANMAR': ('YGN*3 MDY', {'BAGAN': 'MDY | YGN MGY', 'INLE_LAKE': 'SHN | MDY', 'YANGON': 'YGN | BGO'}),
    'MALAYSIA': ('W V B J P', {'BORNEO': 'S | QA', 'CAMERON_HIGHLANDS': 'C | A', 'KUALA_LUMPUR': 'W,V | B'}),
    'BRUNEI': ('B*4 K', {'BRUNEI': 'B | T K'}),
    'INDONESIA': ('B*4 L D BK', {
        'BALIEM': 'PA', 'BALI': 'DK | L', 'BANDA': 'DE', 'BOROBUDUR': 'AA | AB H', 'BROMO': 'N | L W', 'JAKARTA': 'B | D F',
        'KALIMANTAN': 'KT | KU DA', 'KOMODO': 'EB | DK', 'LOMBOK': 'DR | DK', 'RAJA_AMPAT': 'PB', 'SULAWESI': 'DP | DD',
        'SUMATRA': 'BK | BB', 'YOGYAKARTA': 'AB | AA AD'}),
    'SOUTH AFRICA': ('CA', {
        'CAPE_PENINSULA': 'CA | CY CF', 'CAPE_TOWN': 'CA | CY CF', 'CAPE_WINELANDS': 'CL,CJ | CA CY CEM',
        'CHAPMANS_PEAK': 'CA | CY', 'GARDEN_ROUTE': 'CAW | CX CBS'}),
    'NAMIBIA': ('W*3 WB S', {
        'ETOSHA': 'T | SH W', 'FISH_RIVER': 'K | L W', 'NAMIB': 'M | R W', 'SKELETON_COAST': 'S | WB OM'}),
    'GHANA': ('GR*3 GT*2 GW GE AS', {'GOLD_COAST': 'CR | WR GR'}),
    'NIGERIA': ('LSD KJA APP ABJ KAN', {
        'LAGOS': 'KJA,APP,LSD,EKY | AAA', 'OBUDU': 'BKW | CAL', 'ZUMA_ROCK': 'ABJ,RBC | SUL'}),
    'CAMEROON': ('CE*2 LT*2', {'MOUNT_CAMEROON': 'SW | LT CE'}),
    'SENEGAL': ('DK', {'DAKAR': 'DK | TH', 'PINK_LAKE': 'DK | TH'}),
    'ANGOLA': ('LDA', {'KALANDULA': 'MJE | LDA', 'MOON_VIEWPOINT': 'LDA | BGO'}),
    'MOZAMBIQUE': ('MC*3 MP', {'BAZARUTO': 'IB | MC', 'ILHA_DE_MOCAMBIQUE': 'NP | ZA'}),
    'MADAGASCAR': ('T*4 M F A', {'BAOBAB_AVENUE': 'U | T', 'TSINGY': 'M | U T'}),
    'ETHIOPIA': ('AA*3 OR', {'DANAKIL': 'AF | TG', 'ETHIOPIAN_HIGHLANDS': 'AM | AA', 'HARAR': 'HR | OR DR',
                             'LALIBELA': 'AM | AA'}),
    'MALAWI': ('BT LL MZ', {'LAKE_MALAWI': 'MH | BT LL'}),
    'BRAZIL': ('BFA CKP DMV FHT EBZ KNA LMS HAA', {
        'AMAPA': 'NEI,NEP,QLN', 'AMAZON_RIVER': 'JWF,JXA,OAB,PHA | NEI', 'BRASILIA': 'JDP,JFM,JHT,PAB | NFD',
        'CABO_BRANCO': 'MMN,MNB,MOA,QFA | KGF', 'CAPIVARA': 'LVF,LVX,LWA | HPA', 'ESPIRITO_SANTO': 'MPA,MQD,MSB,PPA | KNB',
        'JALAPAO': 'MVL,MWB,MXA | NKA', 'JERICOACOARA': 'HTX,HUB,HYC,OCA | LVM', 'LENCOIS': 'HOL,HPF,NHB | LVG',
        'MARAGOGI': 'MUA,MUP,MVD | KHD', 'MATO_GROSSO': 'JYA,KAA,NJB,QBA | HQH', 'NATAL_DUNES': 'MXH,MYA,NNK | MNA',
        'OLINDA': 'KFD,KGB,KIA,PDA | MMS', 'OURO_PRETO': 'GKJ,GVA,HAA,HGB | LKA', 'PANTANAL': 'HQF,HRB,HSA,NRA | JZA',
        'RIO_DO_RASTRO': 'LWR,LYA,MDA,MKA | IKA', 'RIO': 'KNA,KPX,LAB,LMS | MPB', 'RONDONIA': 'NBB,NCD,NDE | MZP',
        'RORAIMA': 'NAH,NAO,NAV | JWK', 'SALVADOR': 'JKS,JMA,JPB,NTF | HZC', 'SAO_FRANCISCO_RIVER': 'HZB,IAA,IAK | JLC',
        'SAO_PAULO': 'BFA,CKP,DMV,FHT,EBZ | ALM', 'SERRA_GAUCHA': 'IAQ,IKF,IOB,IVA | LXA',
        'TRANSAMAZONICA': 'JTA,JUB,JVC,NSB | HPB', 'VEADEIROS': 'KAV,KCB,NFD,NGA | JDR', 'VILA_VELHA': 'AAB,ALM,AUE,BAB | LWT'}),
    'PERU': ('A*3 B C', {
        'COLCA': 'V | A', 'CUSCO': 'X | A', 'HUACACHINA': 'Y | A', 'KUELAP': 'M | P', 'LIMA': 'A,B,C,D,F',
        'NAZCA': 'Y | A', 'RAINBOW_MOUNTAIN': 'X | Z', 'SACRED_VALLEY': 'X | A', 'TITICACA': 'Z | V X'}),
    'ECUADOR': ('P*2 G*2 A', {'GALAPAGOS': 'W | G', 'QUITO': 'P | I X', 'VOLCANO_AVENUE': 'X | P T H'}),
    'URUGUAY': ('S*4 A', {'PUNTA_DEL_ESTE': 'B | S'}),
}

# Countries whose codes Wikidata (property "licence plate code") covers well enough to check the hand-written ones.
CHECKED = ['GERMANY', 'AUSTRIA', 'SWITZERLAND', 'ITALY', 'POLAND', 'CROATIA', 'SERBIA', 'ROMANIA', 'TURKEY', 'SLOVENIA']


def places():
    """Road-sign name and country of every place of the tour, by its identifier."""
    out = {}
    folder = os.path.join(DATA, 'places')
    for name in sorted(os.listdir(folder)):
        for line in open(os.path.join(folder, name), encoding='utf-8'):
            if line.startswith('place '):
                f = [x.strip() for x in line[6:].split('|')]
                if len(f) > 2:
                    out[f[0]] = (f[1], f[2])
    return out


def split(text):
    """The codes of a list with their own weights: 'B*4 HH' gives [('B', 4), ('HH', 1)]."""
    out = []
    for word in text.replace(',', ' ').split():
        code, _, weight = word.partition('*')
        out.append((code, int(weight or 1)))
    return out


def mix(groups):
    """One weighted list from (codes, part of a thousand) pairs; an empty group gives its part to the first."""
    lost = sum(part for codes, part in groups if not codes)
    total = collections.OrderedDict()
    for i, (codes, part) in enumerate(groups):
        if not codes:
            continue
        if i == 0:
            part += lost
        whole = sum(w for _, w in codes)
        for code, w in codes:
            total[code] = total.get(code, 0) + part * w / whole
    return ' '.join('%s:%d' % (c, max(1, round(w))) for c, w in total.items())


def check(folder):
    """Print the hand-written codes that Wikidata does not know for their country."""
    def rows(name):
        with open(os.path.join(folder, name), encoding='utf-8') as f:
            return [line.split('\t') for line in f.read().split('\n')[1:] if line]
    land = {c: l.split('"')[1].upper() for c, l in rows('lands.tsv')}
    known = collections.defaultdict(set)
    for _, code, c in rows('codes.tsv'):
        known[land.get(c, '?')].add(code.strip('"'))
    for country in CHECKED:
        big, spots = CODES[country]
        mine = {c for c, _ in split(big)}
        for text in spots.values():
            mine.update(c for c, _ in split(text.replace('|', ' ')))
        missing = sorted(mine - known[country])
        print('%s: %d codes, not in Wikidata: %s' % (country, len(mine), ' '.join(missing) or '-'))


def main():
    """Build the code lines and put them between the two marks of data/plates.txt."""
    if len(sys.argv) > 1:
        check(sys.argv[1])
    spots = places()
    lines = []
    for country in sorted(CODES):
        big, own = CODES[country]
        lines.append('code country:%s | %s' % (country, mix([(split(big), 1000)])))
        for ident, text in own.items():
            if ident not in spots or spots[ident][1] != country:
                sys.exit('%s: no such place in %s' % (ident, country))
            here, _, near = text.partition('|')
            here, near = split(here), split(near)
            large = [(c, w) for c, w in split(big) if c not in {x for x, _ in here + near}]
            lines.append('code place:%s | %s' % (spots[ident][0], mix([(here, 760), (near, 180), (large, 60)])))
    path = os.path.join(DATA, 'plates.txt')
    text = open(path, encoding='utf-8', newline='').read()
    head, rest = text.split(BEGIN, 1)
    tail = rest.split(END, 1)[1]
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(head + BEGIN + '\n' + '\n'.join(lines) + '\n' + END + tail)
    print('%d code lines in %d countries' % (len(lines), len(CODES)))


if __name__ == '__main__':
    main()
