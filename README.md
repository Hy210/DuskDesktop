# DuskDesktop

Windows 바탕화면에서 시스템 사용률과 하루 일정을 확인하는 두 개의 독립 위젯입니다. 시계 옆에서 CPU·RAM·GPU 상태를 보고, 달력에서 날짜를 고르면 그날의 일정이 바로 나타납니다. Google 계정 없이 로컬 일정만 사용할 수도 있습니다.

<p align="center">
  <img src="docs/monitor.png" width="380" alt="시계와 시스템 사용률을 보여 주는 모니터링 위젯">
  <img src="docs/calendar.png" width="380" alt="날짜별 표시와 선택한 날의 일정 목록">
</p>

## 시작하기

Windows x64와 PowerShell 7에서 빌드합니다. 개발 PC에는 .NET 10 SDK와 Zig 0.14.1이 필요합니다. 실행 전용 PC에는 .NET 10 Desktop Runtime을 설치하세요.

```powershell
git clone https://github.com/Hy210/DuskDesktop.git
Set-Location DuskDesktop
.\tools\Install-Zig.ps1
.\build.ps1
.\release\Dusk.exe
```

설치 스크립트는 PyPI의 Windows x64용 Zig 패키지를 SHA-256으로 검증한 뒤 프로젝트 안에 풉니다. 설치된 Zig를 쓰려면 설치 단계를 건너뛰고 `.\build.ps1 -Zig 'C:\Tools\zig\zig.exe'`를 실행하세요. 다른 PC로 복사할 때는 **release 폴더 전체**가 필요합니다.

기존 0.5 사용자라면 처음 실행하기 전에 [설정 이전 안내](docs/migration.md)를 확인하세요. 빌드하기 전에는 실행 중인 편집기와 위젯을 종료합니다.

## 위젯 사용법

| 동작 | 조작 |
| --- | --- |
| 위치와 도킹 | 시계 또는 달력의 연월을 드래그합니다. Alt 키를 누르면 도킹을 잠시 해제합니다. |
| 크기와 테마 | 위젯을 우클릭하거나 오른쪽 위 점 세 개를 누릅니다. 각 위젯에서 크기 70~170%, 배경 투명도 0~100%, 색상 테마를 선택할 수 있습니다. |
| 일정 미리보기 | 날짜 아래 막대는 1건, 2건, 3건 이상을 구분합니다. 날짜를 누른 뒤 화살표나 휠로 목록을 넘깁니다. |
| 일정 변경 | 하단의 편집을 누릅니다. 편집기에서 Ctrl+S로 저장하고 Esc로 닫습니다. |
| 숨긴 창 복원과 종료 | Windows 알림 영역에서 Dusk 아이콘을 우클릭합니다. |

사용률은 전원 연결 시 3초, 배터리 사용 시 10초마다 갱신합니다. GPU 수치는 여러 GPU 중 가장 바쁜 엔진의 사용률입니다. 모니터링 창 중앙이 가려지거나 배터리로 전환하면 빛결 애니메이션이 멈춥니다.

## 한국 공휴일

한국 공휴일은 날짜 아래에 붉은색으로 표시합니다. 날짜를 누르면 전체 명칭과 대체공휴일의 원래 명절을 확인할 수 있습니다. 일정 편집기에도 이름을 표시하며 개인 일정 건수와 반복 규칙은 바뀌지 않습니다.

[우주항공청 월력요항](https://www.kasa.go.kr/prog/plcyBrf/brief/kor/sub01_01_04/view.do?plcyBrfNo=431)과 [대체공휴일 규정](https://www.law.go.kr/LSW/lsLinkCommonInfo.do?chrClsCd=010202&lsJoLnkSeq=1027161473)을 참고했습니다. 2024~2035년 오프라인 목록을 사용하며 2028년 이후는 예상일입니다. 새로 지정된 임시공휴일과 선거일은 자동 반영되지 않습니다. 목록은 `src/Dusk.Widget/Calendar/Korea.inc`에서 두 앱이 공유합니다.

## 여러 날짜에 일정 등록하기

<img src="docs/range.png" width="340" alt="5일 선택과 여행 일정 띠">

- 클릭은 하루 선택, 드래그는 양 끝을 포함하는 기간 선택입니다. 드래그 중 월 이동 화살표에 잠시 머무르면 월이 바뀝니다.
- 시작일을 누르고 마지막 날을 Shift+클릭해도 됩니다. Ctrl+클릭으로 날짜를 추가하거나 뺍니다. 달력에서 Esc를 누르면 오늘로 돌아갑니다.
- 하단의 **일정 등록**을 누르고 저장 방식을 선택합니다. 떨어진 날짜를 선택하면 개별 날짜만 가능합니다. 날짜가 연속이면 기본값은 종일 기간 일정입니다.

| 방식 | 저장 결과 |
| --- | --- |
| 기간 일정 | 시작일부터 종료일까지 이어지는 1건 |
| 매일 | 선택 기간에 매일 같은 시각에 반복 |
| 평일만 | 월요일부터 금요일까지 반복. 공휴일은 별도 제외하지 않습니다. |
| 개별 날짜 | 선택한 날짜마다 독립된 일정 생성 |

Google에서는 매일과 평일을 종료 횟수가 있는 반복 일정으로 저장합니다. PC에만 저장할 때는 날짜별로 생성합니다. 반복 및 개별 등록의 시작·종료 시각은 같은 날 안에서 정합니다. Google 개별 등록 중 오류가 발생하면 이미 저장된 건이 있을 수 있으니 새로고침으로 확인하세요.

여러 날에 걸친 일정은 주 단위로 나눠 제목이 있는 띠를 그립니다. 날짜가 겹칠 때 대표 일정 하나를 띠로, 나머지는 점으로 표시합니다. 전체 제목은 날짜를 클릭해 확인하세요.

<img src="docs/registration.png" width="800" alt="평일 반복 일정 등록 예시">

## Google Calendar 연결

편집기에서 **Google로 로그인**을 누르고 브라우저에서 계정과 캘린더 권한을 확인합니다. 기존 연결은 유지됩니다.

직접 빌드할 때는 [Calendar API](https://console.cloud.google.com/apis/library/calendar-json.googleapis.com)를 활성화하고 [데스크톱 앱 OAuth 클라이언트](https://console.cloud.google.com/auth/clients)의 JSON을 루트의 `Auth/google-desktop.json`에 둔 뒤 빌드하세요. Git에서는 제외되지만 빌드된 편집기에서 클라이언트 설정을 추출할 수 있습니다. 개인용 빌드를 공개 배포하지 마세요. 설정 없이 빌드해도 PC 일정과 기존에 저장된 클라이언트는 사용할 수 있습니다.

[대상](https://console.cloud.google.com/auth/audience)이 외부이고 테스트 중이면 캘린더 승인이 7일 후 만료됩니다. 프로덕션으로 전환한 뒤에는 연결을 해제하고 다시 로그인해 새 승인을 받으세요.

<img src="docs/editor.png" width="800" alt="예시 일정으로 렌더링한 Dusk 편집기">

현재는 Google 기본 캘린더 한 개와 연동합니다. 요청 범위 `calendar.events.owned`는 소유한 캘린더의 일정 관리 권한입니다. 기존 PC 일정은 직접 복사할 때만 Google로 보냅니다. 반복 일정은 선택한 회차만 편집하고 특수 일정은 읽기 전용입니다. 다른 기기에서 먼저 수정한 일정은 새로고침 후 다시 편집하세요.

- 저장하면 즉시 반영합니다. 편집기가 열려 있고 입력 중이 아닐 때는 2분마다 확인합니다.
- 편집기가 닫히면 보이는 달의 미리보기만 전원 연결 시 15분, 배터리 사용 시 30분 간격으로 갱신합니다.
- 오프라인에서는 마지막 미리보기가 남을 수 있습니다. Google 변경 사항을 오프라인에서 대기열에 넣는 기능은 없습니다.

## 개발과 검증

```powershell
.\build.ps1 -Configuration Debug
.\scripts\Test.ps1
```

디버그 빌드는 `artifacts/debug`, 테스트 결과는 `artifacts/tests`에 생성됩니다. 자동 테스트는 임시 일정과 모의 HTTP 응답을 사용합니다. 위 화면도 예시 데이터로 만들었습니다.

| 위치 | 역할 |
| --- | --- |
| `src/Dusk.Widget` | C 및 Win32 기반 창, 도킹, 렌더링, 성능 카운터, 일정 미리보기 |
| `src/Dusk.Calendar` | WPF 편집기, 입력 검증, Google 인증 및 일정 저장 |
| `tests` | 로컬 파일, Google API 요청, 충돌, 달력 페이지, 위젯 배치 테스트 |
| `scripts` · `tools` | 빌드, 테스트, 데이터 이전, 컴파일러 준비 |
| `assets/Wallpapers` | 선택형 배경 이미지 |

Visual Studio에서 `DuskDesktop.sln`을 열면 WPF 프로젝트와 네이티브 소스 목록을 볼 수 있습니다. 두 실행 파일을 함께 빌드할 때는 루트의 `build.ps1`을 사용합니다.

사용자 데이터는 `%LOCALAPPDATA%\Dusk`에 저장됩니다. 로컬 일정은 평문이며, OAuth 정보와 일정 미리보기는 Windows 현재 사용자용 DPAPI로 보호합니다. 화면을 공유할 때는 제목이 보이는 달력 위젯을 숨길 수 있습니다.

[저장 위치와 이전 방법](docs/migration.md) · [변경 이력](CHANGELOG.md)
