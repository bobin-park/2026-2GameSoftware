# 플레이어 정보·슬롯 인벤토리·제작

현재 C++/OpenGL 첫 레벨 구현이다. 사용자 기획의 TAP은 **Tab** 키로 해석했다. 기존 작품의 UI 기능을 참고하되 캐릭터 이미지는 프로젝트의 이족보행 기린을 단순 도형으로 그린 독자 이미지다.

## UI 구조 (논리적 Hierarchy)

```text
UI (기존 SceneGraph 화면 공간 루트)
├─ InventoryWindow [Tab / journal]
│  ├─ PlayerPanel (왼쪽)
│  │  ├─ GiraffePortrait (단일 Actor, UI 도형 이미지)
│  │  ├─ Level / HP
│  │  └─ XPBar / 현재 경험치·다음 레벨 요구치
│  └─ InventoryGrid (오른쪽, 8열 × 3행)
│     └─ Slot[0..23]
│        ├─ 선택 배경 / 아이콘 / 수량
│        ├─ 착용 표식
│        └─ DurabilityBar (내구도 아이템만)
├─ Hotbar (현재 페이지의 실제 슬롯 8개)
├─ CraftingWindow [C, 인벤토리 창과 상호 배타적]
└─ Notice / Controls
```

위 구조는 화면 구성이다. 실제 UI Actor는 기존 ActorUIScope의 ui/command 순번 캐시를 사용하며 별도 Unity Canvas나 프리팹을 만들지 않는다. RendererLevel.cpp의 InventorySlotUI를 전체 그리드와 하단 핫바에서 공유한다. UI는 상태를 읽어 표시만 하고 기존 UI 배칭/글자 아틀라스를 재사용한다. 추가 텍스처·3D 미리보기 렌더 패스는 없다.

## 입력과 슬롯 규칙

- Tab으로 창을 열고 닫는다. ESC는 열린 창부터 닫고 이후 누르면 휴식 메뉴를 연다.
- 오른쪽 슬롯 클릭 또는 현재 하단 페이지의 1~8로 선택/사용한다. B는 3페이지를 순환한다. 슬롯 위치는 아이템 종류별 고정 위치가 아니므로 제작된 도구의 실제 위치를 확인한다.
- 창이 열리면 월드 이동·공격 및 클릭 전달을 차단한다. 기존처럼 시간·주민·적 업데이트는 계속되므로 안전한 곳에서 사용한다.
- C는 제작창, 1~5 또는 제작 행 클릭은 제작. Tab과 제작창은 동시에 열리지 않는다.
- 음식은 선택만 하면 왼손에 들고 E로 1개씩 섭취한다. Tab 인벤토리에서도 E로 먹을 수 있다.
  체력과 포만감이 모두 가득 차면 소비하지 않는다. 회복량·신선도 효과는 기존 음식 데이터를 따른다.
  음식 선택 중 굽기·건조·심기·주변 상호작용은 Shift+E를 사용한다. 미역은 기존대로 제작 재료다.
- 빈 슬롯 선택은 기존 선택을 유지한다. 자동 정렬·드래그·분할 이동·버리기는 이번 범위가 아니다.

## 데이터와 거래 API

인간 주민 교감 보상인 ClimateHerb(기후 약초)는 64개 중첩 희귀 자원이다. 슬롯 선택 시 1개를 소비하여 60초 기후 보호를 제공한다. 일반 채집/제작으로 얻지 않으며 Docs/Human_Ecosystem.md를 따른다.

HarvestableObject.h/.cpp에 다음 책임을 분리했다.

- ItemSlot: item(종류), count(슬롯 수량), durability(개별 남은 내구도).
- Inventory: 24개 고정 슬롯, 선택 인덱스와 생존용품 착용 인덱스. At(index)는 읽기 전용 슬롯을 반환한다.
- StackLimit(item): 음식·기초 재료는 64, 도구·계절 용품은 1.
- MaxDurability(item): 곡괭이/도끼 64, 방한복/우산/얼음주머니 120, 일반 자원 0.
- Add(item, count): 기존 스택부터 채운 뒤 빈 슬롯에 나누어 넣는다. 전체 수량이 들어가지 못하면 **아무것도 변경하지 않는다**.
- Count(item): 같은 종류의 모든 슬롯 수량 합계. Remove(item, count)는 필요한 수량이 있을 때만 앞 슬롯부터 차감한다.
- RemoveSelected(): 선택된 정확한 슬롯에서 하나 소비한다. 같은 음식의 다른 스택을 소모하지 않는다.
- Select(page, slot): 실제 슬롯을 선택한다. 생존용품 재선택은 착용 해제, 다른 용품 선택은 교체다. 이후 도구 선택은 기존 용품 착용을 유지한다.
- DamageSlot(index, amount): 해당 개체만 마모시킨다. 0이면 슬롯을 비우고 일치하는 선택/착용 참조를 해제한다. 다른 동일 장비의 내구도에는 영향이 없다.

예를 들어 Add(Banana, 65)는 64개/1개 두 슬롯, Add(Axe, 2)는 내구도 64의 도끼 두 슬롯을 만든다. 데이터 변경 후 다음 렌더에서 아이콘·수량·게이지가 바로 갱신된다.

CraftingSystem은 Inventory 복사본에서 재료를 소모하고 결과를 넣은 뒤 성공 시 원본에 반영한다. CanCraft도 **재료 소모 후 확보되는 빈칸**을 기준으로 검사한다. 재료 부족·공간 부족·잘못된 레시피는 원본을 바꾸지 않는다.

## 레시피

| 결과 1개 | 목재 | 돌 | 미역 |
|---|---:|---:|---:|
| 곡괭이 | 2 | 3 | 0 |
| 도끼 | 3 | 2 | 0 |
| 방한복 | 2 | 0 | 4 |
| 우산 | 3 | 0 | 2 |
| 얼음주머니 | 0 | 3 | 2 |

새 게임/R 초기화는 목재·돌 각 5개를 지급한다. N 새 맵은 아이템과 내구도를 유지하며 재지급하지 않는다. 후반 3개 레시피는 프로토타입이며 얼음 동결 시뮬레이션은 없다.

## 내구도 감소와 게이지

바위에는 선택한 곡괭이, 목재 나무에는 선택한 도끼가 필요하다. 유효한 목 타격으로 자원에 피해를 주거나 채집에 성공하면 해당 도구 내구도를 1 줄인다. 빗나감·중복 타격·도구 부족·보상 공간 부족에서는 줄이지 않는다. 과일·수중 자원은 도구 없이 채집 가능하다.

계절 용품은 보호가 실제로 적용되는 누적 10초마다 1 마모된다. 착용/교체/해제 시 누적 시간을 초기화한다. 휴식 메뉴·사망 중에는 마모되지 않는다. 방한복은 영하, 얼음주머니는 30도 이상, 우산은 30도 이상 낮에 보호된다. 체온 회복·위험 체온의 지속 HP 피해는 Docs/Temperature_Survival.md와 연결한다. 아직 강우는 없어 우산의 비 보호는 API만 제공한다. 피로도·이동속도는 변경하지 않는다.

UI 공식: ratio = clamp(현재 내구도 / 최대 내구도, 0, 1), 바 너비 = 56 × ratio.
- ratio > 0.5: 녹색
- 0.25 < ratio <= 0.5: 황색
- ratio <= 0.25: 적색

게이지는 아이콘 바로 아래이며 장비 수량 대신 내구도를 강조한다. Tab 창 하단에는 선택한 슬롯의 수량과 정확한 내구도 수치도 표시한다. 현재 파손은 제거 방식이며 수리·디스크 저장은 미구현이다.

## 계측·확인 가이드

CPU crafting_transaction, inventory_mutation(ms; 용량 미리 검사도 포함). 프레임 카운터 craft_attempts/craft_successes/harvest_tool_blocked 및 item_durability_lost(감소 포인트 합계), item_broken(파손 개수). UI는 기존 ui_collect/ui_submit/ui_quads/ui_batches/gpu_upload_bytes를 공유한다.

빌드·실행·테스트 실행은 하지 않았다. x64 Debug에서 다음을 확인한다.

1. Tab 토글, 좌우 레이아웃, 기린 이미지·레벨·XP 바, 창 크기 변경.
2. 65개 수량의 64+1 분할, 동일 도구의 별도 슬롯, 가득 찬 가방의 제작·보상 실패 시 원본 보존.
3. 도구 타격 후 해당 바만 감소, 녹색→황색→적색, 파손 시 슬롯과 착용 해제.
4. 슬롯 클릭 시 월드 이동 차단, B 3페이지, C/Tab 상호 전환, ESC 창 닫기.
5. 같은 Release 조건에서 창 열기 전후 프로파일 비교.

독립 CPU 테스트(Visual Studio 개발자 명령 프롬프트):

```bat
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /I SimpleGame Tests\CraftingTests.cpp SimpleGame\HarvestableObject.cpp SimpleGame\StatComponent.cpp SimpleGame\Profiler.cpp /Fe:CraftingTests.exe
CraftingTests.exe
```

Tests/InfiniteWorldTests.cpp는 새 슬롯 위치와 Tab 입력 검사를, Tests/HarvestEnvironmentTests.cpp는 슬롯 용량에 맞는 채집 실패 검사를 포함한다. 실행 명령은 기존 관련 문서를 따른다.
