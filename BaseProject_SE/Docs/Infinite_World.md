# 무한 탐험지와 기초 자원

> 2026-11-03: 기존에 비어 있던 홀수 행·열 일부에 새 자원 5종을 추가했다. 기존 자원 ID와 통로·청크 수명은 유지한다. `Docs/Survival_Content_v12.md` 참고.

> 2026-10-23: 기존 변경 자원·인간 기록을 SaveSystem의 명시적 디스크 저장에 연결했다.
> 아래 과거 세션 전용 설명보다 Docs/Save_Game.md를 우선한다. ID/통로/해제·생성 예산은 유지한다.
> 아직 빌드·실행 확인 전이다.

## 지형 비중 (2026-10-15)

바깥 탐험지는 사막 20%, 초원 50%, 숲 30%의 가중 확률로 생성한다.
중앙 마을/강가/튜토리얼과 기존 BFS·출구는 유지한다. 구역 중심 간격은 약 96 월드 단위이며
seed 기반으로 중심을 흔들고 가장 가까운 중심의 지형을 청크에 할당한다.
경계는 청크 단위이며 부드러운 경계 마스크는 아직 없다. 유한 탐험 면적이 정확히
20:50:30이라는 의미는 아니며 각 구역의 선택 확률이다. 음수 좌표는 floor를 사용한다.
같은 seed/좌표는 같은 지형을 재생성하고 구역별 영구 캐시를 추가하지 않는다.
지면 색은 사막 황토/초원 올리브/숲 짙은 녹색으로 기존 공유 렌더러와 미니맵에 반영한다.
Assets/Biomes 바닥 3종/장식 3종은 SpriteWorldRenderer의 공유 texture array로 초기화 때 로딩한다.
외부 청크 바닥에 지형별 텍스처를 적용하고 바위/목재 자원 그림을 지형별로 교체한다.
과일나무는 기존 열매 위치 보존을 위해 기존 그림을 유지한다. 풀/선인장/고사목 장식은
청크당 최대 4개, 청크 Actor 변환/가시 상태를 따라 제출하며 충돌/보상은 추가하지 않는다.
경계는 아직 청크 단위이며 지형간 전환 마스크는 없다. 반복 경계/UV는 실제 게임에서 확인해야 한다.
자원 분포/ID/열매 상태/인간 AI·기후 규칙은 변경하지 않았다.
기존 world_stream_generate 비용에 포함되며 청크당 9개 구역 후보만 검사한다.
추가 GPU 자원/패스는 없다. 빌드·실행·테스트 실행은 하지 않았다.

## 구현 범위

현재 C++/OpenGL 첫 레벨에 통합한다. 기존 100×100 마을·강가 맵은 유지하고 동서남북의 3타일 너비 출구로 탐험지에 연결한다. 바깥 위험 구역의 인간 NPC 생성·해제·교감은 Docs/Human_Ecosystem.md, 체온 생존은 Docs/Temperature_Survival.md를 따른다. 원작의 아트나 설정은 복제하지 않는다.

InfiniteWorldManager는 FirstLevel의 컴포넌트이며 월드 데이터·생성·로드/해제를 담당한다. SceneGraph는 Actor와 충돌을, Renderer는 공유 메시와 인스턴싱을, HarvestableObject는 내구도·보상을 담당한다.

## 생성과 해제

- 한 청크는 8×8 타일, 타일 폭 4, 청크 폭 32다. 기존 맵과 타일 좌표를 정렬하고 마을 영역과 겹치는 스트리밍 타일은 생성하지 않는다.
- 플레이어 주변 반경 2청크와 진행 방향 2청크 앞의 반경 1청크를 요청한다. 현재 위치에서 가까운 곳을 먼저, 같은 거리에서는 진행 방향을 우선한다.
- 업데이트당 최대 2개 청크를 생성한다. 반경 3청크 바깥의 불필요한 청크는 Actor·Collider·CPU 타일/자원 데이터를 제거한다. 유지 영역은 최대 7×7청크로 제한된다.
- 초기 로드·텔레포트 직후 로딩되지 않은 지면에는 진입하지 못한다. 다음 업데이트에서 가까운 청크부터 준비된다. 일반 이동은 주변 영역이 미리 생성된다.
- 지면·바위·나무·과일 모델은 공유하고 InstanceQueue로 제출한다. 청크마다 고유 GPU 메시를 영구 캐싱하지 않는다. 고정 마을은 계속 보관되며 기존 청크/인스턴스 컬링을 사용한다.
- 생성된 배경은 평지 타일과 seed 기반 지면 색/자원 분포의 초기 버전이다. 고도·동굴·다양한 생물군계는 아직 구현하지 않았다.

## 연결성과 이동

자원은 각 청크의 홀수 행·홀수 열 일부에만 생성한다. 짝수 행·열 전체가 빈 길로 남으며 청크 폭이 짝수여서 이 길이 인접 청크와 이어진다. 반경 0.65의 자원 Collider와 플레이어 반경 0.4를 고려해 통로 폭을 확보한다. 이 구조로 외부 평지에는 자원 때문에 고립된 타일이 생기지 않는다. 기존 중심 맵은 BFS 검사·복구를 유지한다.

외부 클릭 이동은 최대 41×41 타일의 로컬 BFS를 사용하며 현재 로딩된 영역에서만 탐색한다. 기존 경로 갱신 간격을 유지한다. 커서를 움직이는 것만으로 이동 목표가 바뀌지 않는다.

## 자원과 ID

도구 제한과 하단 인벤토리·제작은 `Docs/Crafting_Inventory.md`를 따른다. 바위는 선택된 곡괭이, 목재 나무는 선택된 도끼가 필요하며 기존 목 타격/청크 상태 보존은 유지한다.

- 돌 바위 → 돌, 나무 → 목재, 과일 나무 → 바나나.
- ID는 `stream/<seed>/<chunk_x>/<chunk_z>/resource/<local_tile_index>`로 결정된다. 음수 좌표도 floor로 처리하며 ID는 해시 충돌에 의존하지 않는다.
- 각 자원은 HarvestableObject의 내구도/아이템 데이터를 갖는다. 돌/목재 등은 기존 내구도와
  아이템 2개·EXP 40 보상을 유지한다. 과일 나무는 seed/타일 hash로 열매 1~2개를 배치하고,
  각 열매는 한 번의 전용 채집 적중으로 아이템 1개·EXP 40을 지급한다. 열매에는 반복 타격 내구도가 없다.
  같은 strike로 여러 열매를 받거나, 인벤토리가 가득 찼는데 열매만 소모되는 것을 막는다.
  기존 자원 ID 아래의 고정 열매 슬롯 0/1 비트 상태를 저장해 부분 수확도 재방문 시 복원한다.
- 돌/목재 자원 고갈 시 Actor를 비활성화해 렌더링·충돌을 없앤다. 과일 나무는 열매만 숨기고
  나무 Actor와 충돌을 유지한다. 바나나/코코넛 고갈 상태는 재방문에도 복원하며 재보상하지 않는다.
  인벤토리 Tab에 돌/목재 수량을 추가한다.
- 청크가 제거되어도 **변경된 자원 데이터만** 세션 내에서 보관한다. 부분 손상·고갈 상태를 재방문 시 복원하며 보상을 다시 지급하지 않는다. 손대지 않은 자원은 seed로 재생성한다.
- N/R 새 맵 생성은 다른 seed의 새 월드이므로 변경 기록을 비운다. 게임 종료 후 복원하는 디스크 저장은 아직 없다. 변경 기록의 메모리는 실제 변경한 자원 수에 비례해 증가하며 지형/Actor 활성 메모리 상한과는 별개다.

Reset은 레벨 재생성과 SceneGraph 초기화와 함께 사용한다. 외부 코드가 스트리밍 청크를 영구 편집하거나 옮기는 편집기는 지원하지 않는다. float 좌표와 int 청크 인덱스를 쓰므로 수학적 무한/초장거리 정밀도를 보장하지 않는다. 대규모 장거리 탐험에는 추후 floating origin과 저장 청크 캐시가 필요하다.

## 성능 계측과 확인

CPU: `world_stream_update`, `world_stream_generate`(포함 시간, ms). 카운터: `stream_chunks_loaded`, `stream_chunks_unloaded`(프레임 작업량), `stream_active_chunks`, `stream_resource_overrides`(현재 개수). 타일과 자원은 기존 인스턴스/컬링/업로드/Draw Call 계측을 공유한다. 이동 시 활성 청크 수가 계속 증가하지 않는지, 재방문 시 모델 GPU 캐시 수가 증가하지 않는지 확인한다.

빌드·실행·테스트 실행은 하지 않았다. x64 Debug에서 네 출구 이동, 음수 좌표, 여러 청크 이동/귀환, 부분 채집 후 귀환, 고갈 자원 재보상 방지를 확인한다. 미니맵은 플레이어를 중앙에 고정하고 주변 100×100 월드 영역을 연속적으로 따라간다. 마을 지형과 로딩된 외부 청크, 주민·의뢰·적·전리품·미고갈 자원을 표시하며 미로드 영역은 어둡게 표시한다. 지도 밖 지형과 표식은 UI 좌표에서 잘라내며 플레이어 표식은 마지막에 그린다. 이동/음수 좌표/마을 경계에서 지형과 표식이 함께 움직이고 UI 밖으로 넘치지 않는지 확인한다. 성능은 x64 Release 로그로 확인한다.

```bat
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /I SimpleGame Tests\InfiniteWorldTests.cpp SimpleGame\InfiniteWorldManager.cpp SimpleGame\HumanNPC.cpp SimpleGame\StatComponent.cpp SimpleGame\HarvestableObject.cpp SimpleGame\FirstLevel.cpp SimpleGame\TimeWeatherManager.cpp SimpleGame\WorldManager.cpp SimpleGame\WorldScene.cpp SimpleGame\TutorialWorld.cpp SimpleGame\SceneGraph.cpp SimpleGame\GiraffeController.cpp SimpleGame\NeckActionComponent.cpp SimpleGame\Profiler.cpp /Fe:InfiniteWorldTests.exe
InfiniteWorldTests.exe
```

기존 FirstLevel 연결 CPU 테스트도 InfiniteWorldManager.cpp를 추가 링크한다.
