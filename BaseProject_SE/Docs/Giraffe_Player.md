# 이족보행 기린 주인공

## 조작

- 좌클릭: 커서 지면 좌표를 이동 목표로 지정하고 이동 방향을 바라본다. 첫 레벨에서는 기존 격자 탐색으로 장애물을 우회한다. 튜토리얼에서는 직선 이동과 충돌 정지만 지원한다.
- WASD: 기존 수동 이동을 유지하며 클릭 목표를 취소한다. Shift는 명시적인 달리기 선택이다.
- C: 커서 방향으로 목을 뻗어 채집. Space/J: 같은 방식으로 목 공격.
- E: 대화·의뢰·전리품 회수. 기존 E 즉시 약초/수지/햇돌 채집은 C 목 채집으로 대체했다.
- 목 동작 중 이동/재공격은 잠근다. 시작할 때 조준 방향을 고정하고, 커서 정보가 없으면 현재 방향을 사용한다.
- 일시정지, 입력 초기화, 포커스 이탈, 사망, 레벨 재시작 시 이동 목표/목 동작을 취소한다. 채집으로 열린 대화 중에는 목이 원래 자세로 돌아간다.

No Sleep은 **게임 규칙**이다. 수면·피로도·스태미나를 새로 만들지 않으며 시간대에 따른 이동속도 배율도 없다. 걷기 3.8/달리기 6.5를 유지한다. 실제 기린이 잠을 자지 않는다는 생물학적 주장은 아니다.

## ModelCache와 팩토리

ModelFactory::Create(ModelKind::BipedGiraffe)가 큐브·실린더·타원체를 조합해 몸통, 다리, 긴 목, 머리의 로컬 좌표 메시를 생성한다. 두 다리는 같은 메시를 공유한다. 황금색 피부, 갈색 무늬, 뿔·귀·주둥이로 기린 실루엣을 표현한다.

ModelCache::Get은 모델 종류를 키로 shared_ptr<const GiraffeModel>을 반환한다. 동일 캐시에서 반복 요청하면 같은 불변 객체를 반환하며 도형을 다시 생성하지 않는다. Actor별 위치·애니메이션은 공유 정점을 수정하지 않는다. 기존 InstanceQueue는 각 부품 메시를 GPU에도 캐싱한다.

캐시는 Renderer 수명 동안 유지한다. GPU 인스턴스 캐시를 먼저 해제한 후 ModelCache를 비운다. 메인 스레드 전용이며 런타임 외형 편집, 비동기 로딩, 디스크 모델 저장, 전체 주민 모델 캐시 이전은 이번 범위가 아니다.

## 목 자세와 판정

SceneGraph 구조:

```text
player
├─ player/giraffe/body
├─ player/giraffe/left_leg
├─ player/giraffe/right_leg
└─ player/giraffe/neck
   └─ player/giraffe/head
```

NeckActionComponent는 약 0.25초 확장 → 최대점 1회 판정 → 약 0.35초 복귀로 동작한다. smoothstep으로 보간하며 목의 로컬 Z 스케일은 1→9, Y 스케일은 1→0.23으로 바꿔 목을 앞으로 낮추며 뻗는다. 목 기준점은 Y=1.1, 머리 연결점은 로컬 (0, 2.4, 0.4)이다. 머리는 부모 스케일의 역수를 적용해 자체 크기를 유지한다.

기본 플레이어 변환에서 최대점 머리 중심은 전방 3.6, 높이 약 1.65다. 커서까지의 거리가 아니라 **고정 최대 확장 거리**를 사용한다. 대상에서 약 3~4 단위 떨어져 조준한다.

머리 Actor의 실제 월드 위치에 반크기 (0.85, 1.8, 0.85)의 월드 축 정렬 트리거 박스를 놓고, 적 중심/채집물 점과 검사한다. 높이 여유는 지면 채집물과 인간 상체를 함께 지원하기 위한 프로토타입 값이다. 기존 XZ 경로 충돌 검사로 벽·물·바위 너머 타격을 차단한다. 정확한 메시 충돌이나 물리 엔진은 아니다.

한 동작에서 최대점 이벤트는 한 번만 발생한다. 적 하나당 해당 이벤트에서 한 번만 피해/처치 보상을 주며 이미 채집한 지점은 재처리하지 않는다. 최대점 계산에는 렌더링과 같은 SceneGraph 행렬을 사용한다. 플레이어 부모 변환은 반영하되 이 프로토타입의 지면 이동/충돌은 기존 월드 XZ 규칙을 유지한다. 제어기가 목/머리/다리의 로컬 자세를 매 업데이트 소유하므로 외부 코드가 같은 로컬 변환을 동시에 덮어쓰면 안 된다.

## 파일과 계측

- ModelCache.h/.cpp: 모델 팩토리·불변 CPU 모델 캐시.
- GiraffeController.h/.cpp: 쿼터뷰 지면 좌표 역변환, 클릭 이동, 조준, 기존 키보드 이동.
- NeckActionComponent.h/.cpp: 목 동작 상태·자세·최대점 이벤트·트리거 검사.
- WorldScene.cpp: 입력 요청/업데이트 순서와 Actor 자세 연결.
- FirstLevel.cpp: 실제 채집·피해·경험치·전리품 처리.
- RendererLevel.cpp: 공유 부품 모델을 Actor 행렬로 제출.

첫 레벨 경로는 목표 변경/경유점 도달 또는 0.25초마다 다시 계산한다. 매 프레임 모델을 재생성하거나 경로 전체를 BFS로 다시 찾지 않는다. 세부 성능 필드는 Performance_Profiling.md를 따른다.

## 사용자 검증

빌드·게임 실행·테스트 실행은 하지 않았다. Visual Studio x64 Debug로 기능을 확인하고 x64 Release로 성능을 비교한다.

1. 첫 레벨·튜토리얼에서 두 다리·긴 목·기린 머리가 보이며 주민은 기존 모델인지.
2. 해상도 변경/줌/카메라 이동 후 좌클릭 위치와 도착점이 일치하는지.
3. 첫 레벨 장애물 우회, 불가능한 위치 클릭, WASD 전환, Shift·포커스 이탈·ESC 동작.
4. C 채집/Space·J 공격 시 목과 머리가 함께 확장·복귀하고 최대점 이전에는 판정하지 않는지.
5. 적·채집물 반복 보상 방지, 벽 너머 타격 방지, 사망·N/R/T 전환 시 상태 초기화.
6. CPU 모델 캐시 miss는 최초 요청 때만, 이후 hit 증가인지. 그림자와 목 컬링이 정상인지.

CPU 테스트 소스 GiraffeTests.cpp는 최대점 이벤트/머리 크기/복귀/취소, 클릭 이동/낮밤 속도, 채집 타이밍을 다룬다. 다음 명령은 사용자가 실행한다.

```bat
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /I SimpleGame Tests\GiraffeTests.cpp SimpleGame\SceneGraph.cpp SimpleGame\WorldScene.cpp SimpleGame\FirstLevel.cpp SimpleGame\TutorialWorld.cpp SimpleGame\Profiler.cpp SimpleGame\GiraffeController.cpp SimpleGame\NeckActionComponent.cpp /Fe:GiraffeTests.exe
GiraffeTests.exe
```

ModelCacheTests.cpp는 반복 요청 포인터 동일성·불변 공유 수명을 검사한다. 별도 테스트 대상에서 SimpleGame.cpp를 제외한 게임 구현 파일과 기존 GLEW/freeglut/OpenGL/GDI 라이브러리를 연결한다. Geometry 구현이 Renderer.cpp에 있어 링크 의존성은 남지만 이 테스트 자체는 GL 컨텍스트를 생성하거나 GPU 메서드를 호출하지 않는다. 기존 FirstLevelTests도 지연 타격/C 채집 규칙에 맞춰 수정했다. 모두 미실행 상태다.
