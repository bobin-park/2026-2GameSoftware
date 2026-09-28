# 목 채집 · RPG 성장 · 낮밤 그림자

## 연결 흐름

대상 클릭 → 사거리/장애물 검사 → 고개 숙이기 최대점 → 전용 목 히트박스 → 내구도 감소 → 내구도 0이면 아이템 지급 및 EXP → 필요 EXP 충족 시 레벨 상승·HP 완전 회복.

기존에 폐기한 목 스케일 늘리기는 되살리지 않는다. 고개 숙이기 모션을 유지하며 자원에는 머리 중심 반크기 (0.85, 2.2, 0.85)의 전용 세로 판정 범위를 사용한다. 이는 높은 과실/수중 자원까지 닿도록 한 프로토타입 히트박스이며 정밀한 입 접촉/길이 연장 애니메이션은 아니다.

## StatComponent

- 최대 HP = 100 + 12 × (Level - 1)
- 기본 공격력 = 14 + 4 × (Level - 1)
- 다음 레벨 EXP = 60 + 40 × (Level - 1), 최대 레벨 30
- 남은 EXP를 이월하며 한 번에 여러 레벨 상승 가능. 상승할 때마다 현재 HP를 새 최대 HP로 회복한다.
- 음수/0 EXP 거부, 큰 보상 합산은 64비트 계산, 누적 EXP는 기존 1억 한도를 유지한다.

기존 PlayerStats는 StatComponent를 상속하는 얕은 호환 어댑터다. 기존 금화·회복약·부적·방어·처치 기록은 유지하며 부적 공격력은 기본 공격력에 별도로 더한다. 퀘스트·전투·자원 보상 모두 같은 AddExperience를 사용한다.

## HarvestableObject와 Inventory

첫 레벨에 바나나·코코넛·미역·다슬기를 하나씩 배치한다. 높은 과실은 막힌 지형의 나무 Y=3.4, 수중 자원은 물 타일 Y=-0.25이며 인접한 이동 가능 지면에서 채집할 수 있는 위치만 선택한다. 지형을 추가로 막거나 기존 연결성을 변경하지 않는다.

- 내구도: 바나나/미역/다슬기 28, 코코넛 42. 피해는 현재 공격력.
- 완료 보상: 해당 아이템 2개, EXP 40.
- HitSource::Body는 항상 거부한다. 몸통 이동/E 줍기로 새 자원을 채집할 수 없다.
- NeckAction의 공격 ID로 같은 공격의 중복 판정을 거부한다. 고갈 자원은 추가 EXP/아이템을 지급하지 않는다.
- Inventory는 24개 실제 슬롯을 보관하며 재료·음식은 슬롯당 64개, 장비는 개별 슬롯/내구도를 사용한다(`Docs/Crafting_Inventory.md`). 전체 보상을 넣을 수 없으면 고갈/EXP 지급을 하지 않는다.
- Tab 가방에 수량 표시. 지도 초록 표식이 새 자원이며, 약 2.4~3 단위 거리에서 과실/수중 자원을 클릭한다.
- N 새 맵은 성장·인벤토리를 유지하며 자원을 새로 배치한다. R 성장 초기화와 튜토리얼 전환은 초기화한다. 저장/아이템 소비/주기적 리스폰은 이번 범위가 아니다.

목 판정은 물을 통과할 수 있지만 다른 바위/건물은 통과하지 못한다. 대상 나무의 지지 타일만 예외다. 현재 경로 검사는 생성된 타일 데이터를 기준으로 하며 외부 편집기로 옮긴 장애물의 3D 메시까지 추적하는 물리 레이캐스트는 아니다. 자원 위치와 표시·활성화는 Actor/SceneGraph를 사용한다. 자원 모델은 종류별로 한 번 생성해 기존 InstanceQueue로 렌더링한다.

## DayNightShadowController

TimeWeatherManager의 시각을 입력받아 표면→태양 방향, intensity, shadowsEnabled를 계산하는 순수 CPU 제어기다. 같은 방향을 월드 diffuse/bias와 그림자 카메라 모두에 전달한다. 오전과 오후의 그림자 방향이 바뀌고 태양 고도에 따라 길이가 달라진다.

- 06:00 이상 18:00 미만: 기존 3×3 PCF soft shadow 사용. 일출/일몰 광량은 0에 가깝게 감소.
- 18:00 이상 또는 06:00 미만: 태양은 지평선 아래, intensity 0.025. 그림자 FBO clear·깊이 draw·그림자용 컬링·GPU 타이머 패스를 모두 생략한다.
- 밤에는 셰이더도 shadow map을 샘플링하지 않는다. 이전 낮의 깊이 텍스처가 남아도 적용되지 않는다. 다음 아침에는 새 깊이를 렌더링한다.
- 그림자 텍스처 자체는 유지해 매일 재할당하지 않는다. 일시정지 중에는 시각과 태양 방향도 유지한다.
- 2048 고정 크기의 기존 카메라 추적 그림자 맵을 유지한다. 지평선 근처의 아주 긴 그림자는 맵 밖에서 잘릴 수 있다. CSM/천문학적 태양 궤도는 구현하지 않는다.

## 계측과 확인

CPU: stat_progression, harvest_resolve, day_night_shadow_update. 카운터: player_level_ups, harvest_neck_hits, harvest_rewards, sun_shadows_enabled(0/1). 기존 neck_trigger_events와 함께 중복/누락을 확인한다. 야간 shadow GPU 표본이 없는 것은 패스 생략 결과이며 0ms 측정값으로 취급하지 않는다.

빌드·실행·테스트 실행은 하지 않았다. x64 Debug에서 채집 2~3회 타격, 중복 보상 방지, 레벨업 완전 회복, 가방 수량, 06시/18시 그림자 전환을 확인한다. x64 Release에서 같은 지도·해상도로 낮과 밤의 shadow draw 및 GPU 시간을 비교한다.

CPU 회귀 테스트(사용자가 선택 실행):

```bat
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /I SimpleGame Tests\HarvestEnvironmentTests.cpp SimpleGame\StatComponent.cpp SimpleGame\HarvestableObject.cpp SimpleGame\DayNightShadowController.cpp SimpleGame\FirstLevel.cpp SimpleGame\TimeWeatherManager.cpp SimpleGame\InfiniteWorldManager.cpp SimpleGame\HumanNPC.cpp SimpleGame\WorldManager.cpp SimpleGame\WorldScene.cpp SimpleGame\TutorialWorld.cpp SimpleGame\SceneGraph.cpp SimpleGame\GiraffeController.cpp SimpleGame\NeckActionComponent.cpp SimpleGame\Profiler.cpp /Fe:HarvestEnvironmentTests.exe
HarvestEnvironmentTests.exe
```

기존 FirstLevel 연결 테스트에도 StatComponent.cpp/HarvestableObject.cpp를 추가 링크해야 한다.
