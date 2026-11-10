# GLFW 창·입력·루프 전환

공식 GLFW 3.4 소스와 라이선스를 ThirdParty/GLFW에 포함한다. 공식 배포의 Windows 소스 목록과
_GLFW_WIN32 설정에 따라 직접 C 컴파일한다. 외부 설치·네트워크·CMake 없이 VS 프로젝트에서
정적으로 링크하므로 별도 GLFW DLL을 배포하지 않는다. 기존 GLEW DLL은 ThirdParty/GLEW에서
플랫폼별로 복사한다. 라이브러리 경로는 ProjectDir 기준이다.

지원 환경: Windows 10/11, VS 2022의 C++ 데스크톱 개발/v143/Windows SDK, x64 및 Win32.
다른 드라이브나 사용자 경로에서도 솔루션 빌드에 절대 경로나 로컬 패키지 설치를 요구하지 않는다.
Windows/GDI/WIC/모니터 서버는 기존 의존성이므로 다른 운영체제 지원을 의미하지 않는다.

## 유지한 동작과 성능 경계

- OpenGL 3.3 compatibility, 깊이 24bit, MSAA 0. 기존 HUD 호환 배열과 렌더 패스를 유지한다.
- steady_clock 누적기, 1/60초 고정 업데이트, 지연 누적 최대 0.1초, GameManager 달력 1회 갱신을 유지한다.
- 기본 CPU 60Hz 프레임 제한은 glfwWaitEventsTimeout으로 대기한다. SG_UNCAPPED=1은 대기를 생략한다.
- swap interval 0을 명시한다. 모니터 주사율에 의한 추가 제한을 피하며 드라이버 강제 VSync는 별개다.
- 키 반복을 무시하고 상태를 갱신 단계에서 처리한다. 양쪽 Shift, Tab/ESC/Enter, 휠,
  왼쪽 버튼 누름/해제, 드래그를 유지한다. 커서는 창 좌표에서 framebuffer 좌표로 변환한다.
- 포커스 상실/최소화 시 입력·이동을 초기화하고 게임을 일시정지한다. 0.1초 이벤트 대기로 유휴 CPU를 줄인다.
- GL 컨텍스트가 유효한 동안 렌더러·GPU 계측을 해제하고 마지막에 창과 GLFW를 종료한다.
- 기존 render/present_wait/DrawCall/GPU 계측을 사용한다. 새 렌더 패스·매 프레임 로드·glFinish는 추가하지 않는다.

## 확인 결과

MSVC 개발 도구 환경에서 x64/Win32 Debug/Release 빌드 4종 통과.
GLFWContextTests에서 숨김 OpenGL 3.3 호환 컨텍스트, GLEW, 버퍼 교환 10회 통과
(NVIDIA GeForce RTX 5060). dumpbin으로 FreeGLUT DLL 의존성 제거 확인.
첫 직접 MSBuild 실행의 MSPDB140.DLL 오류는 vcvars 환경 및 x64 호스트 도구 사용으로 해결했다.

동일 렌더 객체·seed 42·360프레임 자동 종료의 GLUT/GLFW 비교 실행 파일을 별도로 생성했지만
Windows 애플리케이션 제어 정책이 두 게임 실행 파일을 차단했다. 전체 게임·입력 체감·1080p FPS 비교는
미확인이다. 따라서 성능 저하가 없다고 단정하지 않는다. 보안 정책을 우회하지 않는다.

사용자 확인: x64 Release에서 동일 seed/해상도/지도/이동 경로, 같은 VSync/SG_UNCAPPED와
SG_PROFILE 설정으로 60프레임 이후 frame_interval_ms, CPU/GPU p50/p95, present_wait와
draw_calls를 비교한다. 실행·창 확대/축소·배율·포커스·드래그·종료도 확인한다.
기존 FreeGLUT 라이브러리는 과거 테스트 소스 호환을 위해 보존하지만 게임은 참조하지 않는다.

개발자 명령 프롬프트에서 `msbuild SimpleGame.sln /p:Configuration=Release /p:Platform=x64 /m`으로 빌드한다.
Win32 구성은 솔루션에서 x86으로 선택한다. VC++ 런타임은 Visual Studio 개발 환경에 포함된 것을 사용한다.
GLFW 공식 빌드 안내: https://www.glfw.org/docs/3.4/compile.html
