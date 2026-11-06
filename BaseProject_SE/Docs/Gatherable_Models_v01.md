# 식물 섬유·점토·버섯 승인 모델 적용

후속 수정: 식물 섬유 잎 밑부분/끝의 퇴화 삼각형 152개 때문에 실제 로더가 `degenerate_triangle`로
파일을 거부하는 문제를 수정했다. 정규화·float32 변환 후 해당 면을 제외하며 원본 Blender는 보존한다.
`Tests/Run_Environment_Import_Validation.cmd gatherables-only`로 실제 EnvironmentMesh::Read의
세 채집물 로딩과 체크섬이 유효한 퇴화 면 거부를 포함한 43개 검사를 통과했다.
`Tools/Blender/validate_gatherable_meshes.py`도 삼각형 면적까지 검사한다. 게임 화면 확인은 별도다.

승인한 `Art/Blender/Gatherables_v01/Woodland_Gatherables_v01.blend`의 세 컬렉션을
기존 FiberPlant / ClayDeposit / MushroomPatch 모델에 연결했다. 생존 규칙·배치 seed·자원 ID·
타격 위치·보상 수량·저장 형식은 변경하지 않는다. 기존 저장에서도 같은 채집 지점의 외형만 바뀐다.

## 리소스

`SimpleGame/Assets/Models/Gatherables_v1/`에 식물 섬유 2,512 / 점토 1,392 / 버섯 4,056삼각형의
공유 SGMESH1 메시를 둔다. 컬렉션별 중심과 최저점을 피벗으로 정규화해 지면에 접지한다.
기존 resource Actor의 높이 보정·크기 2.2·중앙/외곽 공유 인스턴싱을 사용한다.

가느다란 잎맥·버섯 갓 아래 주름은 작은 게임 화면에서 생략하고 큰 버섯 갓은 감량했다.
원본 Blender 모델은 변경하지 않았다. 월드 재질은 기존 불투명 정점색 경로를 사용하므로
원본의 절차 범프를 그대로 실행하지는 않는다. 식물 바람 애니메이션은 이번 범위에 포함하지 않는다.

`Assets/UI/Items/gatherables-v1.png`는 승인 원본을 직접 렌더한 768×256 투명 배경 아틀라스다.
왼쪽부터 식물 섬유·점토·버섯이며 인벤토리·퀵바·제작 재료 표시에 공유한다.
UI 숫자/이름 표시 정책과 슬롯 중심·개수 표시는 기존 구조를 유지한다.

`Tools/Blender/export_gatherables_v01.py`로 원본 해시 확인, 메시 생성, 아이콘 렌더를 재현한다.
Build 후 모델·manifest·아이콘을 실행 폴더에 복사하도록 프로젝트 설정을 추가했다.

## 검사

MSVC /Zs 구문 검사, clang-format, 프로젝트 XML 파싱을 통과했다.
메시 헤더·체크섬·정점 수 상한·유한 좌표·단위 법선·색 범위·접지 피벗을 검사했다.
아이콘 아틀라스는 직접 렌더해 확인했다. 게임 빌드·실행과 실제 화면/FPS는 확인하지 않았다.

x64 Debug 빌드 후 새 지도 또는 기존 저장에서 식물 섬유·점토·버섯의 크기·접지·채집을 확인한다.
Tab/퀵바/제작 도감에서 아이콘이 각 슬롯 중심에 표시되는지도 확인한다.
