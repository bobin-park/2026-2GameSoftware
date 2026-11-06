# 리소스별 원본과 커밋 단위

최근 채집물 5종은 리소스 하나당 커밋 하나로 묶는다.
각 커밋에는 해당 종류의 독립 Blender 원본·검토 렌더·게임용 메시와 개별 아이콘을 포함한다.

| 리소스 | 독립 제작 폴더 | 게임 메시 |
|---|---|---|
| 식물 섬유 | Art/Blender/Resources/PlantFiber_v01 | Gatherables_v1/plant-fiber.sgmesh |
| 나뭇가지 | Art/Blender/Resources/Twig_v01 | TreeDrops_v1/twig.sgmesh |
| 점토 | Art/Blender/Resources/Clay_v01 | Gatherables_v1/clay.sgmesh |
| 버섯 | Art/Blender/Resources/Mushroom_v01 | Gatherables_v1/mushroom.sgmesh |
| 수지 그릇 | Art/Blender/Resources/Resin_v02 | TreeDrops_v1/resin.sgmesh |

`Tools/Blender/split_gatherable_sources.py`는 기존 원본을 변경하지 않고 독립 파일을 만든다.
각 manifest에는 기존 제작 원본 및 게임 메시 해시를 기록한다. 파일 재개방과 단일 리소스 포함 여부를 검사한다.
게임용 메시·아이콘·배치·채집·저장 동작은 이 정리로 변경하지 않는다.

여러 리소스가 함께 쓰는 제작 장면·내보내기 도구·아틀라스·manifest·게임 연결 코드·회귀 검사는
별도 공통 커밋으로 둔다. 기존 통합 Blender 장면과 비교 이미지는 제작 이력 및 재현용으로 보존한다.
Visual Studio 작업 상태·디버깅 설정·빌드 결과는 각각 별도 커밋으로 구분한다.
