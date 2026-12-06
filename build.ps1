param(
	[switch]$Test,
	[string]$Compiler = 'g++'
)

$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
	New-Item -ItemType Directory -Path build -Force | Out-Null
	$flags = @('-std=c++17', '-Wall', '-Wextra', '-Wpedantic', '-Wshadow', '-finput-charset=UTF-8', '-fexec-charset=UTF-8', '-Iinclude')
	$objects = @()
	foreach ($source in Get-ChildItem src -Recurse -Filter '*.cpp' | Where-Object { $_.Name -ne 'main.cpp' }) {
		$object = Join-Path 'build' ($source.FullName.Substring($PSScriptRoot.Length + 1).Replace('\', '_').Replace('/', '_') + '.o')
		& $Compiler @flags -c $source.FullName -o $object
		if ($LASTEXITCODE -ne 0) { throw "Compilation failed: $($source.Name)" }
		$objects += $object
	}
	& $Compiler @flags -static src/main.cpp @objects -o build/night_shift.exe
	if ($LASTEXITCODE -ne 0) { throw 'Application build failed' }
	if ($Test) {
		foreach ($name in @('AbilitiesTests', 'GameTests', 'Lab3Tests')) {
			$executable = "build/$name.exe"
			& $Compiler @flags -static "tests/$name.cpp" @objects -o $executable
			if ($LASTEXITCODE -ne 0) { throw "Test build failed: $name" }
			& (Join-Path $PSScriptRoot $executable)
			if ($LASTEXITCODE -ne 0) { throw "Tests failed: $name" }
		}
	}
} finally {
	Pop-Location
}
