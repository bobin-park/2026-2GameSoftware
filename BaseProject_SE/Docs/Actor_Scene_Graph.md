# Actor와 SceneGraph

> 2026-10-24 환경은 Environment3D 공유 메시, 캐릭터·아이템은 SpriteWorldRenderer로 표시한다.
> Actor/충돌/수명 규칙은 그대로다. 최신 렌더링 경계는 Docs/Hybrid_3D_World.md를 따른다.

> 2026-10-14: ActorGeometryScope/Geometry/ModelCache의 3D 전환 어댑터는 제거했다. 현재 SpriteWorldRenderer가 Actor 변환/가시성을 읽어 공유 quad로 출력한다. SceneGraph 소유·충돌 캐시와 목/머리 판정은 유지한다. Docs/Legacy_3D_Removal.md 참고.

## 기본 규칙

화면에 배치하는 월드 객체는 `Actor`로 식별하고 `World::scene`이 소유한다. 부모·자식 관계는 `SceneGraph::Reparent`로만 변경한다. UI는 `SceneSpace::Screen`인 별도 루트를 사용한다. OpenGL과 게임 규칙은 Actor 클래스에 넣지 않는다.

```text
World::scene
├─ world
│  ├─ scenery: 지형 셀, 주택, 나무, 호수, 장식
│  ├─ actors: 플레이어, 주민, 몬스터, 채집물, 전리품
│  └─ effects: 빌보드 이펙트
└─ ui: 화면 공간 패널과 텍스트
```

Actor에는 ID, 이름, 로컬 Transform, 부모 ID, 활성화·표시 상태가 있다. 충돌 컴포넌트는 그래프가 Actor ID로 보관하고, 렌더 컴포넌트는 Geometry의 Actor별 메시 구간으로 연결한다. 모델 부품인 팔·다리·지붕은 독립적으로 제어할 필요가 없다면 하나의 Actor에 묶는다.

## API 사용

```cpp
world.SynchronizeScene(false); // 초기 배치가 아직 구성되지 않은 경우
auto& graph = world.scene;
auto& group = graph.Create("village-group", graph.Find("world")->Id());
Actor* house = graph.Find("house/0");
if (house)
{
    graph.Reparent(house->Id(), group.Id());
    Transform transform = group.LocalTransform();
    transform.position = {4, 0, 0};
    group.SetLocalTransform(transform);
    house->SetVisible(false); // 렌더링만 숨김, 충돌은 유지
    house->SetActive(false);  // 렌더링·충돌·연결된 게임 업데이트 중단
}
```

- `Reparent`는 **로컬 변환을 유지**한다. 부모가 바뀌면 월드 위치도 달라질 수 있다.
- 월드 위치 보존이 필요하면 변경 전 `WorldPosition`을 기록하고 변경 후 `SetWorldPosition`을 호출한다.
- 부모의 이동·Y축 회전·비균일 크기를 행렬로 합성한다. 화면 공간에서는 회전을 Z축에 적용한다.
- 플레이어와 몬스터의 방향은 `WorldYaw` / `SetWorldYaw`로 제어한다.
- 순환 관계, 존재하지 않는 부모, 월드/화면 공간 사이의 재부모 설정을 거부한다.
- `Destroy`는 자식과 충돌 컴포넌트도 제거한다. 명시적으로 제거한 배치 이름은 어댑터가 자동으로 되살리지 않는다. `Create`로 같은 이름을 명시적으로 새로 만들거나 레벨을 다시 시작하면 재배치할 수 있다.
- 포인터를 장기간 보관하지 않는다. 삭제·레벨 전환 이후에는 ID로 다시 `Find`하고 null을 확인한다. ID는 그래프 초기화 후에도 재사용하지 않는다.
- `world`, `scenery`, `actors`, `effects`, `ui`는 엔진 루트다. 루트 제어에는 활성화·표시 상태를 사용하고 레벨 초기화는 게임 메뉴를 사용한다.

## 기존 게임 연결과 전환 경계

- `WorldScene.cpp`는 기존 `World`/`FirstLevel`의 게임 데이터와 Actor 사이의 호환 계층이다. 업데이트 전에 그래프의 위치·방향을 읽고, 게임 업데이트 후 변경된 위치·방향을 그래프에 기록한다. 주민의 활동 기준점도 외부 배치 이동량을 반영한다.
- 주민 대화, 채집, 전리품 획득과 전투는 기존 규칙을 유지한다. Actor 비활성화/명시적 삭제는 해당 대상의 업데이트와 상호작용에서 확인한다. 플레이어 비활성화 시 현재 프로토타입의 게임 업데이트 전체가 정지한다.
- 정적 충돌은 그래프의 월드 변환과 같은 역행렬을 사용한다. 보이지 않게 하는 것과 충돌을 끄는 것은 다르다. 영 크기처럼 역행렬을 만들 수 없는 변환은 렌더링·충돌에서 제외하며 월드 위치 설정도 실패할 수 있다.
- 첫 레벨의 적 경로 탐색은 변환된 충돌 정보를 확인한다. 다만 맵 경계와 탐색 격자는 기존 고정 크기다. 전체 맵을 경계 밖으로 이동하거나 확대하는 월드 편집기는 이번 범위가 아니다.
- `ActorGeometryScope`가 기존 절차식 렌더 코드의 모델 부품을 하나의 Actor로 묶는다. 별도로 묶지 않은 장식 도형도 Actor를 통해 출력한다. 이는 기존 모델 생성 코드를 보존하는 **전환용 어댑터**이며, 범용 ECS나 에디터를 추가한 것은 아니다.
- 이름이 있는 게임 객체(`player`, `resident/0`, `house/0`, `cell/0`, `herb/0`, `loot/1` 등)를 장기 제어 대상으로 사용한다. 자동 생성 장식 이름(`scenery/object/N`)과 HUD 명령 이름(`ui/command/N`)은 현재 배치/출력 순서에 종속된 임시 식별자다. UI 구성 변경을 견디는 위젯 ID나 저장 ID로 사용하지 않는다.
- 일반 HUD는 화면 공간 Actor의 변환을 렌더 큐에 수집하고 인접한 동일 텍스처 명령을 배치한다. 독립적인 레이아웃·이벤트 위젯 시스템은 아직 도입하지 않았다.
- 정적 메시 원본과 기존 모델 캐시는 유지한다. 변환·표시 상태가 달라진 경우에만 정적 렌더 버퍼를 갱신한다. 그림자와 본 렌더링은 동일한 변환 결과를 사용한다.
- 새 게임 객체는 명시적인 이름으로 그래프에 배치하고, 모델은 로컬 좌표로 작성하는 방향을 우선한다. 기존 데이터 배열을 즉시 모두 없애거나 퀘스트 규칙을 Actor 안에 합치지 않는다.

## 확인 방법

이번 변경에서 게임 빌드·실행 및 테스트 실행은 하지 않았다. Visual Studio **x64 Debug**에서 빌드한 뒤 다음을 확인한다.

1. 첫 레벨의 건물·주민·지형과 한글 UI가 기존처럼 보이는지.
2. 이동·달리기·생활 의뢰·선택 전투·전리품 획득과 공격 방향이 유지되는지.
3. 부모 이동·회전·크기 변경 시 자식의 렌더링과 충돌이 함께 바뀌는지.
4. 표시 상태와 활성화 상태의 차이, 삭제한 Actor의 재출현 방지.
5. N/R/T 전환 시 이전 그래프가 남지 않는지, 튜토리얼의 물·불·그림자가 유지되는지.

CPU 회귀 테스트는 게임 프로젝트에 포함하지 않는다. Visual Studio 개발자 명령 프롬프트에서 별도로 실행할 수 있다.

```bat
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /I SimpleGame Tests\SceneGraphTests.cpp SimpleGame\SceneGraph.cpp SimpleGame\WorldScene.cpp SimpleGame\FirstLevel.cpp SimpleGame\TimeWeatherManager.cpp SimpleGame\InfiniteWorldManager.cpp SimpleGame\HumanNPC.cpp SimpleGame\StatComponent.cpp SimpleGame\HarvestableObject.cpp SimpleGame\WorldManager.cpp SimpleGame\TutorialWorld.cpp SimpleGame\Profiler.cpp SimpleGame\GiraffeController.cpp SimpleGame\NeckActionComponent.cpp /Fe:SceneGraphTests.exe
SceneGraphTests.exe
```

부모 변환, 비균일 크기와 역행렬, 순환 방지, 비활성화, 재귀 삭제, 충돌 이동, 게임 좌표 동기화, 레벨 전환 후 ID 무효화를 검사한다. 테스트 소스만 작성했으며 아직 실행하지 않았다.

기린 주인공은 player 아래 body/left_leg/right_leg/neck 부품 Actor를 두고, head는 neck의 자식이다. 목과 머리의 월드 행렬은 렌더링과 최대 숙임 타격 판정에서 공유한다. 월드 Transform은 로컬 Pitch를 지원하며 T * R_yaw * R_pitch * Scale로 합성한다. 화면 공간 회전은 기존 Z축 규칙을 유지한다. Pitch는 기린 비충돌 부품의 자세 제어에 사용하며 지면 충돌체의 기울이기는 현재 지원 범위가 아니다. 부품 정점은 ModelCache가 공유한다. 세부 항목은 `Docs/Giraffe_Player.md`를 따른다.
