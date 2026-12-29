param([string]$Installer, [string]$Python = "python", [switch]$CheckOnly)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot
if (!(Test-Path "$root/FractureUkraine.uproject")) {throw "Missing project"}
$base = Join-Path $root ".agents/skills"
$name = "ue5-archviz-auto"
$skill = Join-Path $base $name
$link = Join-Path "$root/Skills" $name
if ($Installer) {
    if ($CheckOnly) {throw "CheckOnly cannot install"}
    $src = Get-Item -LiteralPath $Installer
    if ($src.Name -ne "install-ue5-archviz.py") {throw "Unexpected installer name"}
    if ((Test-Path $skill) -and (Get-ChildItem -Force $skill)) {throw "Existing skill preserved"}
    & $Python -B $src.FullName --skills-dir $base
    if ($LASTEXITCODE) {throw "Installer failed"}
}
if (!$CheckOnly) {
    [void][IO.Directory]::CreateDirectory($skill)
    [void][IO.Directory]::CreateDirectory("$root/Skills")
    if (!(Test-Path -LiteralPath $link)) {
        New-Item -ItemType Junction -Path $link -Target $skill -ErrorAction Stop | Out-Null
    }
}
$junction = Get-Item -Force -LiteralPath $link
if ($junction.LinkType -ne "Junction" -or $junction.Target -ne $skill) {throw "UE skill path conflict"}
foreach ($part in "SKILL.md","agents/openai.yaml","scripts/audit.py","scripts/wheels.py") {
    if (!(Test-Path -LiteralPath "$skill/$part" -PathType Leaf)) {throw "Missing $part. Supply the reviewed original installer."}
    if ((Get-FileHash "$skill/$part").Hash -ne (Get-FileHash "$link/$part").Hash) {throw "UE path mismatch"}
}
& $Python -B -c "import ast,pathlib,sys; [ast.parse(p.read_text(encoding='utf-8-sig'),filename=str(p)) for p in pathlib.Path(sys.argv[1]).rglob('*.py')]" $skill
if ($LASTEXITCODE) {throw "Python syntax failed"}
$version = (Get-Content -Raw "$HOME/.pi/agent/install/current-version").Trim()
$modules = "$HOME/.pi/agent/install/releases/$version/node_modules"
$js=@'
const {readFileSync: read} = require("node:fs");
const {pathToFileURL} = require("node:url");
const [skill, modules] = process.argv.slice(2);
const yaml = require(modules + "/yaml");
const head = read(skill + "/SKILL.md", "utf8").match(/^---\r?\n([\s\S]*?)\r?\n---\s*$/m);
if (!head || head.index !== 0) throw Error("Invalid frontmatter");
const meta = yaml.parse(head[1]);
const ui = yaml.parse(read(skill + "/agents/openai.yaml", "utf8")).interface;
const name = "ue5-archviz-auto";
if (meta.name !== name || !meta.description?.trim() || !ui.display_name?.trim() ||
    !ui.short_description?.trim() || !ui.default_prompt?.includes("$" + name)) throw Error("Check metadata");
import(pathToFileURL(modules + "/@earendil-works/pi-coding-agent/dist/core/skills.js").href).then(pi => {
    const result = pi.loadSkillsFromDir({dir:require("node:path").dirname(skill), source:"project"});
    if(result.diagnostics.some(d=>d.path?.includes(name)) ||
       result.skills.filter(s=>s.name===name).length!==1) throw Error("Pi skill discovery failed");
    console.log("OK: YAML, Python syntax, Unreal path, Pi loader");
}).catch(err => {console.error(err);process.exitCode=1});
'@
$js | node - $skill $modules
if ($LASTEXITCODE) {throw "Metadata or discovery failed"}
