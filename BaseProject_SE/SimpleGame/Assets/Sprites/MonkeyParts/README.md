# 원숭이 몸통/꼬리 분리 리소스

내장 imagegen으로 제작한 body-motion.png와 tail-parts.png를 런타임에 연결한다.
body-motion은 걷기/idle 통합 시트이며 tail-parts는 같은 월드 배칭의 별도 sampler를 사용한다.
원본 Walk/monkey.png는 초상화용으로 보존한다. 상세 규칙은 Docs/Monkey_Player.md를 따른다.

## body-motion.png

4열×4행 통합 시트. 위에서부터 앞쪽 걷기, 뒤쪽 걷기, 앞쪽 idle, 뒤쪽 idle이다.
각 행은 왼쪽부터 시간 순서의 4프레임이다. 꼬리는 포함하지 않는다.
걷기는 접지→통과→반대 접지→반대 통과를 반복하고 팔은 다리와 반대로 흔든다.
낮은 발 들기와 작은 몸통 움직임을 목표로 제작했다. 실제 발 미끄러짐은 게임 확인이 필요하다.
걷기와 idle의 색감/비율을 통일하고 런타임에서도 동일 높이 기준으로 정규화한다.
로딩 시 위/아래 절반을 기존 texture array의 clip 8/9로 나눠 업로드한다.
별도 렌더 패스나 매 프레임 이미지 로딩은 추가하지 않는다.
기존 body-walk.png와 body-idle.png는 통합 시트로 대체되어 삭제했다.
사용하지 않는 Actions/monkey-tail-gather.png와 그 설명/프롬프트도 삭제했다.
이전 제작 프롬프트는 변경 이력으로 유지한다.

보행 참고: https://learn.toonboom.com/modules/walk-cycle-animation/topic/walk-analysis1
제작 프롬프트: Walk_Atlas_Rework_Prompt.md.

## tail-parts.png

body-motion.png의 갈색/크림색을 기준으로 색상을 맞췄다. Tail_Color_Prompt.md 참조.
평상시 idle/걷기는 고정 곡선을 사용하며 이동 위상에 따른 길이 증가를 제거했다.
채집 때의 확장과 판정은 유지한다.

| 위치 | 용도 |
| --- | --- |
| 위 왼쪽 | 허리 연결부 |
| 위 가운데 | 곡선 메시용 중간 스트립 |
| 위 오른쪽 | 펴진 끝부분 |
| 아래 왼쪽 | 열린 갈고리 끝 |
| 아래 가운데 | 반쯤 감긴 끝 |
| 아래 오른쪽 | 감아 쥐는 끝 |

상하 가장자리의 외곽선과 갈색 면이 있는 중간 스트립을 곡선의 길이 방향으로 매핑하고,
끝부분만 교체한다. 길이를 늘려도 폭은 유지한다. 실제 UV/연결 폭/끝 pivot은 등록 전
측정·보정해야 하며 이 생성 이미지가 곧바로 무봉제 타일링된다고 보장하지 않는다.
꼬리 전체를 단일 그림으로 확대하지 않는다. 감긴 부분의 빈 공간에는 특정 열매를 넣지 않았다.

권장 연결: player 하위 body/tail Actor, 허리 고정점→곡선→끝 위치를 SceneGraph로 관리.
원본 바디의 꼬리가 함께 그려지지 않도록 새 body를 사용해야 한다. 끝의 월드 좌표로
판정하고 열매는 별도 Actor로 붙인다. 공유 아틀라스/배칭과 기존 도구 제한을 유지한다.
부품 알파 경계는 초기화 때 측정하고 본체는 시트 공통 pivot을 사용한다.
빌드/게임 재생/조립 결과 확인은 수행하지 않았다. MSBuild가 MonkeyParts PNG를 자동 복사한다.

프롬프트: Generation_Prompts.md.
