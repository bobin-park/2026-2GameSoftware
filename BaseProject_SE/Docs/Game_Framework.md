# 핵심 프레임워크와 절차적 월드 (2026-09-27)

> 새 지도는 시작점과 모닥불 주변의 최소 통행 공간을 확보하고, 가까운 곳부터 시드 기반 숲 지형을 생성한다.
> 시작점 서쪽 한 칸에 연료 60초의 모닥불을 두며, 고정 십자 길과 고리형 강 대신 인근에 둥근 호수를 배치한다.
> 주민과 집은 모닥불 주변을 피해 배치하며
> 환영등은 의뢰 시작 후 표시한다. 집 6채는 시작점에서 12~26 단위 이내에 시드로 배치하고,
> 집 사이 8단위 간격과 외곽 진입 통로를 확보한다. 모닥불 셀을 막아도 BFS 연결성이 유지되는지 검사한다.
> 중앙 안전 구역은 기존 강가·탐험지와 함께 내부 지도 레이어로 사용한다.

> 2026-10-23: GameManager에 명시적 저장/불러오기를 추가했다. 기본 새 지도 진입과 달력 1회 갱신은 유지한다.
> 버전/안전 교체/키 조작/기존 CPU 테스트 링크 변경은 Docs/Save_Game.md를 따른다. 빌드·실행 확인 전이다.

## 책임과 수명

- `GameManager::Instance()`: 복사 불가능한 함수 로컬 static 싱글톤. World 소유, 초기화, 고정 업데이트, 종료를 담당한다. GLUT는 입력 상태와 프레임 시간만 전달한다. OpenGL 자원은 기존 Renderer가 소유한다.
- `TimeWeatherManager::Instance()`: 메인 스레드 전용 싱글톤. 시간·계절·기온을 계산하며 상태 조회만 제공한다. 게임 규칙이나 렌더링을 호출하지 않는다.
- `WorldManager`: 싱글톤이 아닌 CPU 생성 서비스. seed로 GeneratedWorld를 반환한다. 반환된 타일·레이어 스냅샷은 FirstLevel이 소유하고 기존 Actor/충돌/내비게이션/청크 렌더링으로 연결한다.

GameManager::Initialize 전 GetWorld는 예외를 발생시킨다. 재초기화·Shutdown 뒤 World 참조는 무효다. 기본 실행은 GameManager의 World를 사용한다. 독립 테스트용 World::Update는 전역 날씨 시간을 진행시키지 않는다.

2026-10-26 새 생존 시작: 새 Initialize/R은 기본 480초 달력·봄 1일 08:00으로 초기화한다. N은 기존 달력을 유지하고 불러오기는 저장된 설정/시각을 복원한다. 아래 과거 지도 재생성 시 달력 유지 설명보다 이 구분을 우선한다.

## 시간과 계절

기본값은 현실 480초(8분)/하루, 3일/계절, 봄 1일 08:00 시작이다(2026-10-26 사용자 확정). 이전 저장은 저장된 시간 설정을 유지한다. `Configure(TimeWeatherSettings)`로 조절하며 설정 성공 시 달력을 초기화한다. 06~18시 낮, 나머지는 밤이다. 낮밤 밝기를 셰이더 uniform으로 전달하며 밤에도 조작 가능한 밝기를 유지한다. 태양 방향과 그림자 카메라는 DayNightShadowController로 연동하며 밤에는 그림자 패스를 생략한다. 자세한 내용은 Docs/Harvest_Progression_Shadows.md를 따른다.

| 계절 | 상태 | 기준 기온 |
|---|---|---:|
| 봄 | 황사 | 18°C |
| 여름 | 폭염 | 36°C |
| 가을 | 단풍 | 14°C |
| 겨울 | 혹한 | -16°C |

기온은 시간대에 따라 기준 ±4°C로 순환한다. `State()`는 season/weather/dayOfYear/hour/temperatureCelsius/daylight/isNight/revision을 제공한다. revision은 상태 갱신 식별자이며 이벤트 큐가 아니다. 큰 시간 간격도 연 단위 나머지 계산으로 처리한다. 음수·비유한 dt, 잘못된 설정은 거부한다. 게임 메뉴·포커스 이탈의 일시정지 동안 달력도 멈춘다. 지역 재생성은 달력을 유지하고 새 GameManager 초기화는 달력을 리셋한다.

황사 입자와 단풍 메시 교체는 아직 구현하지 않았다. 폭염·혹한 체온 생존은 StatComponent가 상태를 소비하며 `Docs/Temperature_Survival.md`를 따른다. No Sleep 이동속도에는 영향을 주지 않는다.

## 세 레이어와 진입 정책

25×25 타일, 타일 폭 4의 단일 연속 맵이다. 중심 마을, 주변 강가 띠, 외곽 탐험지의 **의미상 레이어**이며 서로 겹치는 높이층은 아니다. 레이어별 지면 색과 HUD 지역명이 다르다. 강줄기 반경·장애물·마을 건물 배치는 seed에 따라 바뀐다. 기존 선택 전투 공터는 탐험지로 분류하고 마을에는 몬스터를 자동 생성하지 않는다.

새 첫 레벨 진입은 기본적으로 새 seed를 사용한다. 메뉴 N/R도 seed를 증가시켜 새 맵을 생성한다(N: 성장 유지, R: 성장 초기화). 명시적으로 동일 seed를 주면 재현 가능한 동일 맵을 만든다. 맵 안에서 마을/강가 경계선을 넘을 때마다 현재 맵을 재생성하지는 않는다. 기존 튜토리얼은 별도 고정 맵으로 유지한다.

## 고립 영역 방지

1. 외곽 벽·중심 시작점·주요 통로를 확보하고 강/바위/건물을 생성한다.
2. 시작점에서 상하좌우 BFS를 수행한다. 모든 이동 타일을 검사하며 대각선 접촉만으로 연결됐다고 보지 않는다.
3. 미방문 지면에서 이미 방문한 영역까지 BFS로 통로를 찾아 바위/물을 지면으로 전환한다. 건물과 외곽 벽은 보존한다. 강을 가로지르는 연결부는 현재 지면형 건널목이다.
4. 연결성을 다시 검사한다. 각 반복은 최소 하나의 고립 지면을 연결하며 반복 상한은 타일 수다.
5. 수리 실패 시 최대 8개의 결정적 후보를 시도하고, 모두 실패하면 예외를 반환한다. 불완전한 맵을 정상 성공으로 노출하지 않는다.

한 타일 너비 4는 기존 플레이어 충돌 반경 0.4보다 충분히 크다. 생성 보장은 초기 타일 맵에 적용된다. 외부 코드가 이후 Actor를 옮겨 길을 막으면 다시 검증하는 편집기 기능이 별도로 필요하다. 셀 스트리밍/저장/비동기 로딩은 아직 도입하지 않는다.

## 계측과 확인

기존 world_generate에 더해 time_weather_update, world_connectivity_repair CPU 구간과 world_generation_attempts/world_generation_bfs_nodes/world_generation_carved_cells 카운터를 추가했다. 메시에 대한 기존 캐싱·청크·인스턴싱을 유지하며 계절 변경 때문에 정적 메시를 매 프레임 재생성하지 않는다.

빌드·실행·테스트 실행은 하지 않았다. x64 Debug에서 N/R 재진입, 세 구역 이동, 연결 통로, 클릭 이동·주민·퀘스트 유지, HUD의 낮밤·계절·기온과 일시정지를 확인한다. 성능은 같은 seed의 x64 Release 로그로 비교한다.

FrameworkTests.cpp는 128개 seed의 연결성·재현성·세 레이어·경계/건물 보존, 강제 고립 수리, 계절 순환·큰 dt·잘못된 입력, 싱글톤 수명·일시정지를 다룬다. VS 개발자 명령 프롬프트에서 선택적으로 실행한다:

```bat
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /I SimpleGame Tests\FrameworkTests.cpp SimpleGame\GameManager.cpp SimpleGame\TimeWeatherManager.cpp SimpleGame\WorldManager.cpp SimpleGame\SceneGraph.cpp SimpleGame\WorldScene.cpp SimpleGame\FirstLevel.cpp SimpleGame\InfiniteWorldManager.cpp SimpleGame\HumanNPC.cpp SimpleGame\StatComponent.cpp SimpleGame\HarvestableObject.cpp SimpleGame\TutorialWorld.cpp SimpleGame\Profiler.cpp SimpleGame\GiraffeController.cpp SimpleGame\NeckActionComponent.cpp /Fe:FrameworkTests.exe
FrameworkTests.exe
```

기존 FirstLevelTests/SceneGraphTests/GiraffeTests를 개별 빌드할 때도 WorldManager.cpp를 링크해야 한다.
