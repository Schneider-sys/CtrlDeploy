# -*- coding: utf-8 -*-
import io
p = "src/CtrlDeploy.cpp"
with io.open(p, "r", encoding="utf-8-sig", newline="") as f:
    t = f.read()

# 1) 结构体字段
old = """    bool bAutoDeploy;     // AllowCtrlDeploy.AutoDeploy
    int  nTranslucency;   // AllowCtrlDeploy.Translucency(0/25/50/75)"""
new = """    bool bAutoDeploy;     // AllowCtrlDeploy.AutoDeploy
    int  nAutoDeployDelay; // AllowCtrlDeploy.AutoDeployDelay(逻辑帧,默认 60)
    int  nTranslucency;   // AllowCtrlDeploy.Translucency(0/25/50/75)"""
assert old in t
t = t.replace(old, new, 1)

# 2) 注释补子键
old = """//   AllowCtrlDeploy.AutoDeploy=yes       单位闲置约 4 秒后自动部署"""
new = """//   AllowCtrlDeploy.AutoDeploy=yes       单位闲置后自动部署
//   AllowCtrlDeploy.AutoDeployDelay=60   闲置多少逻辑帧后部署(默认 60 帧)"""
assert old in t
t = t.replace(old, new, 1)

# 3) 读值
old = """        if (!entry.bAutoDeploy)
        {
            szValue[0] = 0;
            GetPrivateProfileStringA(pszSection, "AllowCtrlDeploy.AutoDeploy", "no",
                                     szValue, sizeof(szValue), szPath);
            entry.bAutoDeploy = ParseYesNo(szValue);
        }"""
new = """        if (!entry.bAutoDeploy)
        {
            szValue[0] = 0;
            GetPrivateProfileStringA(pszSection, "AllowCtrlDeploy.AutoDeploy", "no",
                                     szValue, sizeof(szValue), szPath);
            entry.bAutoDeploy = ParseYesNo(szValue);
        }

        szValue[0] = 0;
        GetPrivateProfileStringA(pszSection, "AllowCtrlDeploy.AutoDeployDelay", "",
                                 szValue, sizeof(szValue), szPath);
        if (szValue[0])
        {
            const int nValue = atoi(szValue);

            if (nValue > 0 && nValue <= 3600)
                entry.nAutoDeployDelay = nValue;
        }"""
assert old in t
t = t.replace(old, new, 1)

# 4) 初始化
old = """    pEntry->bAutoDeploy   = false;
    pEntry->nTranslucency = 75;"""
new = """    pEntry->bAutoDeploy    = false;
    pEntry->nAutoDeployDelay = 60;
    pEntry->nTranslucency = 75;"""
assert old in t
t = t.replace(old, new, 1)

# 5) 日志
old = """    Log("[switch] %s AllowCtrlDeploy=%s ShowBuilding=%s AutoDeploy=%s Translucency=%d",
        pszUnitID, pEntry->bAllow ? "yes" : "no",
        pEntry->bShow ? "yes" : "no",
        pEntry->bAutoDeploy ? "yes" : "no", pEntry->nTranslucency);"""
new = """    Log("[switch] %s AllowCtrlDeploy=%s ShowBuilding=%s AutoDeploy=%s Delay=%d Translucency=%d",
        pszUnitID, pEntry->bAllow ? "yes" : "no",
        pEntry->bShow ? "yes" : "no",
        pEntry->bAutoDeploy ? "yes" : "no",
        pEntry->nAutoDeployDelay, pEntry->nTranslucency);"""
assert old in t
t = t.replace(old, new, 1)

# 6) PollAutoDeploy 使用 per-unit 延迟
old = """        ++pTracker->stillFrames;

        if (pTracker->stillFrames < AUTO_DEPLOY_IDLE_FRAMES)
            continue;"""
new = """        ++pTracker->stillFrames;

        const int delay = (pEntry->nAutoDeployDelay > 0)
            ? pEntry->nAutoDeployDelay : AUTO_DEPLOY_IDLE_FRAMES;

        if (pTracker->stillFrames < delay)
            continue;"""
assert old in t
t = t.replace(old, new, 1)

with io.open(p, "w", encoding="utf-8-sig", newline="") as f:
    f.write(t)
print("patched")
