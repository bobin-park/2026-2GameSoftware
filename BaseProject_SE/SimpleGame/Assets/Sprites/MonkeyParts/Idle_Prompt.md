# 원숭이 idle 시트

도구: 내장 imagegen. 편집 참고: body-walk.png. 결과: body-idle.png.
꼬리 없는 몸통 앞/뒤 각 4프레임, 양발 접지·팔 내림·미세 호흡.
기존 MSBuild MonkeyParts PNG glob으로 실행 폴더에 복사한다.
정지 이미지/크기/투명 코너 확인만 수행했다. 빌드·실행 검증은 하지 않았다.

Use case: precise-object-edit. Edit target: monkey body sprite sheet. Make a dedicated IDLE sheet of EXACTLY 8 isolated poses, same 4-column 2-row layout and same character size/proportions/style as input. TOP4: same front-right three-quarter view; BOTTOM4: same back-right three-quarter view. All eight poses stand quietly upright, BOTH feet planted close together under hips, knees relaxed, not striding, no raised knee, no running, no spread legs. Arms hang relaxed down beside body, hands not reaching forwards. Four very subtle breathing phases per row, feet and head center remain fixed, no hopping or turning. Preserve brown fur, cream muzzle/belly, eyes, small forehead, ears, hair tuft, ink outline and paper paint identity. NO TAIL (tail is separate in game), no props, no shadows, no ground, labels, frames or text. Actual transparent background/gutters. Match existing sheet's 2:1 canvas and grid anchors, ample margins, identical standing height in all cells.
