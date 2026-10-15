# 캐릭터별 걷기 시트

내장 imagegen으로 승인된 world-atlas-eyes-v5.png를 참고해 제작했다.
각 PNG는 앞/뒤 2행 × 보행 4프레임 = 8포즈다. 좌우는 런타임 반전한다.

| 파일 | 대상 |
| --- | --- |
| giraffe.png | 기린 주민 솔 |
| rabbit.png | 토끼 주민 |
| bear.png | 곰 주민 |
| fox.png | 여우 주민 |
| owl.png | 부엉이 주민 |
| hunter.png | 적/사냥꾼 인간 |
| traveler.png | 비선공 인간 |
| monkey.png | 원숭이 초상화용 원본 · 월드 clip 8/9는 MonkeyParts/body-motion.png 사용 |

동물은 기본 무의상, 인간은 기존 의상이다. 기린은 다리 자세를 추가 편집했다.
각 행은 접지/통과/반대 접지/반대 통과 루프를 의도한 4프레임이다.
프레임의 실제 동작감은 게임 실행 후 확인해야 한다. 걷기 시트가 별도 공격 시트를 포함하지는 않는다.

WIC로 시작 시 한 번 읽고 알파 여백을 분석해 프레임을 분리한다. 생성 이미지의 행/열
위치를 균등 4등분으로 단정하지 않는다. 프레임마다 알파 경계를 측정하고, 같은 캐릭터의
최대 높이를 공유해 발 아래 기준으로 출력한다. 8개 시트는 하나의 texture array에
원본 RGBA를 패딩 업로드하며 이미지 파일은 자르거나 재저장하지 않는다.

MSBuild가 PNG 8개를 실행 파일 옆 Assets/Sprites/Walk로 복사한다.
현재 코드의 8개 파일은 필수이며 삭제하면 콘솔에 누락 경로/clip 번호를 표시하고 초기화가 실패한다.
현재는 원숭이를 포함한 8종이 필수다. 원숭이 clip 8/9는 ../MonkeyParts/body-motion.png이며
정지 시에도 접지 포즈를 사용한다. 별도 꼬리는 ../MonkeyParts/tail-parts.png를 사용한다.
monkey.png는 초상화에 필요하다. 게임 등록 전 기록은 Monkey_Prompt.md를 따른다.
제작 프롬프트는 Generation_Prompts.md를 따른다. 폴더 내 복구용 시안은 보관하지 않는다.

곰·여우·남자아이 시트는 Correction_Prompts.md로 보폭/무릎/팔 자세를 추가 수정했다.
게임 코드에서는 WalkClipForCell로 해당 시트의 연결을 명시한다. 이동하지 않는 안내 주민
(예: 고정 브루노)은 보행을 재생하지 않으며, 애니메이션을 위해 AI를 강제로 이동시키지 않는다.
