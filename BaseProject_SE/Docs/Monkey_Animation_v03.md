> 최신 사망 동작은 앞으로 쓰러지는 v04입니다. [v04 문서](Monkey_Animation_v04.md)를 참고하세요. 이 버전은 비교용으로 보관합니다.

# 원숭이 뒤로 넘어지는 사망 동작

2026-10-28. 사용자 요청에 따라 v02의 측면 사망을 뒤로 넘어지는 사망으로 교체했다. v02 원본과 4종 표정·눈깜박임·다른 6종 몸 동작은 보존한다.

## 결과물

- `Art/Blender/Monkey3D_Animation_v03/Woodland_Monkey_Animation_v03.blend`
- 사망 액션: `Monkey_Anim_v03_Death`, 1–65프레임, 24fps, 약 2.67초.
- `Renders/`: 사망 6개 대표 프레임과 마지막 측면 렌더.
- `backward-death-review.mp4`: 저장된 원본을 다시 열어 렌더한 정면·측면 영상.
- `manifest.json`, `validation.json`, `review.json`: 원본 해시·동작·검사·영상 정보.

## 동작 변경

앞을 -Y로 보는 Blender 저작 좌표에서 뒤는 +Y다. 골반을 중심으로 월드 X축의 음의 회전만 사용해 상체를 뒤로 넘긴다. 옆으로 눕히던 월드 Y축 회전과 머리의 반대 측면 회전·위치 이동은 제거했다.

무릎이 풀림 → 상체가 뒤로 젖혀짐 → 등을 대고 누움 → 마지막 자세 유지의 흐름이다. 초기 22프레임은 발 IK로 지지하고 그 해를 FK에 옮긴 뒤 23프레임부터 발을 놓는다. 꼬리는 등이 바닥에 닿기 전에 몸 옆으로 빠지도록 돌렸다. 마지막 57–65프레임은 정지한다. 피격 반응에서 눈감은 사망 표정으로 바뀌는 흐름은 유지한다.

## 검사

저장 원본을 다시 열어 사망 65프레임의 유한 좌표, 지면 접촉, 프레임 사이 이동과 마지막 정지 상태를 검사했다. 최종 몸의 위쪽 축은 약 `(0, 0.99917, 0.04079)`이므로 뒤쪽 +Y로 넘어지고 옆축 X 성분은 0이다. 지면 최대 편차는 약 0.000336, 마지막 정지 오차는 0, 최종 머리 최저점은 0이며 몸 메시 최저점은 약 0.01851이다(Blender 저작 단위).

기존 여섯 동작의 대표 프레임에서 몸통 변형 차이는 0이고, 얼굴 좌표/UV·표정 드라이버·6개 표정 맵과 원본 파일 해시를 보존했다. 실제 정면·측면 렌더로 최종 자세를 확인한다. 영상은 24fps 저작 프레임을 두 프레임 간격으로 렌더해 12fps로 조립한다.

## 재현과 경계

Blender 5.2 `--background --factory-startup --python-exit-code 1 --python`으로 실행한다.

1. `Tools/Blender/build_monkey_backward_death.py`
2. `Tools/Blender/validate_monkey_backward_death.py`
3. `Tools/Blender/render_monkey_backward_death_review.py`

게임 로더·사망 판정·실제 지형·FPS에는 아직 연결하지 않은 Blender 저작 수정이다. 다른 동작과 표정의 구현은 `Docs/Monkey_Animation_v02.md`를 따른다. v02 측면 동작은 제작 이력으로 보관한다.
