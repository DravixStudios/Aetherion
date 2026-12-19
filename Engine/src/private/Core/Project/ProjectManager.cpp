#include "Core/Project/ProjectManager.h"
#include <algorithm>
#include <fstream>

String SplitPath(const String &path, const String &delim)
{
  Vector<String> parts;

  /* Convert path from string to filesystem path */
  std::filesystem::path fsPath(path);

  /* Split path in parts */
  for (const auto &part : fsPath)
  {
    parts.push_back(part.string());
  }

  const Vector<String>::iterator it =
      std::find(parts.begin(), parts.end(), delim);

  /* Erase everything before the delimitator */
  if (it != parts.end())
  {
    parts = Vector<String>(it, parts.end());
  }

  /* Remove the last part (filename) */
  if (!parts.empty())
  {
    parts.pop_back();
  }

  /* Reconstruct the path */
  std::filesystem::path result;
  for (const String &part : parts)
  {
    result /= part;
  }

  return result.string();
}

ProjectManager *ProjectManager::m_instance;

ProjectManager::ProjectManager() : m_assetMgr(nullptr)
{
}

/**
 * Open a project
 *
 * @param projectPath Project path
 *
 * @returns True if success
 */
bool ProjectManager::OpenProject(const String &projectPath)
{
  if (!this->m_assetMgr)
    this->m_assetMgr = AssetManager::GetInstance();

  /* Separate filename and directory */
  Directory projectDir = {};
  String projectFile;

  {
    const fs::path p(projectPath);

    if (fs::exists(p) && fs::is_regular_file(p) && !fs::is_directory(p) &&
        p.has_extension() && p.extension() == ".aethproj")
    {
      projectFile = p.filename().string();

      const String dir = p.parent_path().string();
      projectDir.name = dir;
    }
    else
    {
      Logger::Error("ProjectManager::OpenProject: Invalid project file");

      return false;
    }
  }

  /* Read project file */
  Project::Asset projectAsset = {};
  {
    std::ifstream file(projectPath);

    if (!file.is_open())
    {
      Logger::Error("ProjectManager::OpenProject: Failed opening project {}",
                    projectFile);
      return false;
    }

    /* Parse JSON file */
    json j;

    try
    {
      j = json::parse(file);
    }
    catch (const json::parse_error &e)
    {
      Logger::Error("ProjectManager::OpenProject: JSON parse error {}",
                    e.what());
      return false;
    }

    /* Check project file fields */
    if (!j.contains("name") || !j.contains("description") ||
        !j.contains("editorScene") || !j.contains("runtimeScene"))
    {
      Logger::Error("ProjectManager::OpenProject: Missing required fields in "
                    "project file");
      return false;
    }

    projectAsset = j.get<Project::Asset>();
  }

  Logger::Info("ProjectManager::OpenProject: Opening project {}",
               projectAsset.name);

  /* Check if project directory exists */
  if (!projectDir.Exists())
  {
    Logger::Error(
        "ProjectManager::OpenProject: Project directory does not exist: {}",
        projectPath);
    return false;
  }

  /* Check if project directory is valid */
  if (!projectDir.IsValid())
  {
    Logger::Error("ProjectManager::OpenProject: Invalid project directory: {}",
                  projectPath);
    return false;
  }

  /* Check if assets directory exists */
  Directory assetsDir = {};
  const fs::path assetsPath = fs::path(projectDir.name) / "Assets";
  assetsDir.name = assetsPath.string();

  if (!assetsDir.Exists())
  {
    Logger::Error(
        "ProjectManager::OpenProject: Assets directory does not exist");
    return false;
  }

  /* Check if assets directory is valid */
  if (!assetsDir.IsValid())
  {
    Logger::Error("ProjectManager::OpenProject: Invalid Assets directory");
    return false;
  }

  /* Initialize project tree */
  this->m_tree = ProjectTree::Create(assetsDir);

  /* Store project required directories */
  this->m_assetsDir = assetsDir;
  this->m_projectDir = projectDir;

  /*
      Search for all .aeth files
      and load asset infos.

      If found a directory, create
      a node and add it to the
      project tree
  */
  for (const auto &entry : fs::recursive_directory_iterator(assetsPath))
  {
    /*
        If current entry is a directory,
        create a node and add it to the
        project tree
    */
    if (entry.is_directory())
    {
      const fs::path relPath = fs::relative(entry.path(), assetsPath);

      Ref<ProjectTree::TreeNode> parentNode = this->m_tree.root;
      fs::path buildPath = assetsPath;

      for (const auto &part : relPath)
      {
        buildPath /= part;

        Ref<ProjectTree::TreeNode> existing =
            this->m_tree.FindNodeByRelativePath(this->m_tree.root, buildPath);

        if (existing)
        {
          parentNode = existing;
          continue;
        }

        Directory dir = {};
        dir.name = buildPath.string();

        /* Check if valid directory */
        if (!dir.IsValid() || !dir.Exists())
          continue;

        Ref<ProjectTree::TreeNode> newNode =
            this->m_tree.CreateNode(dir, parentNode);
        parentNode = newNode;
      }

      continue;
    }

    /* Check if is a regular file */
    if (!entry.is_regular_file())
    {
      continue;
    }

    /* Check file extension */
    if (entry.path().extension() != ".aeth")
      continue;

    /* Check if file is open */
    std::ifstream file(entry.path(), std::ios::binary);
    if (!file.is_open())
      continue;

    /* Read magic number, version and raw asset type */
    uint32_t nMagic = 0;
    uint64_t nVersion = 0;
    uint32_t nRawType = 0;

    file.read(reinterpret_cast<char *>(&nMagic), sizeof(nMagic));
    file.read(reinterpret_cast<char *>(&nVersion), sizeof(nVersion));
    file.read(reinterpret_cast<char *>(&nRawType), sizeof(nRawType));

    /*
        Check if magic number is our AETH magic
        We do this just for filtering valid .aeth
        files, AssetManager will do the same.
    */
    if (nMagic != MAGIC_NUMBER)
    {
      file.close();
      continue;
    }

    const EAssetType type = static_cast<EAssetType>(nRawType);
    file.close();

    /* Get the current asset path */
    const String assetPath = SplitPath(entry.path().string(), "Assets");
    const String fullPath = entry.path().string();

    this->m_assetMgr->RegisterAsset(fullPath, type);

    /* Find asset node */
    const fs::path relPath =
        fs::relative(entry.path().parent_path(), assetsPath);

    Ref<ProjectTree::TreeNode> node = this->m_tree.root;
    fs::path buildPath = assetsPath;

    for (const auto &part : relPath)
    {
      buildPath /= part;

      Ref<ProjectTree::TreeNode> existing =
          this->m_tree.FindNodeByRelativePath(this->m_tree.root, buildPath);

      if (existing)
      {
        node = existing;
      }
    }

    /* Register asset and add it to the node */
    const AssetHandle asset = this->m_assetMgr->RegisterAsset(fullPath, type);
    this->m_tree.AddAsset(node, asset);
  }

  /* Call OnProjectOpenedCallback */
  if (this->m_onProjectOpened)
  {
    const String projectName = fs::path(projectPath).filename().string();
    this->m_onProjectOpened(projectAsset);
  }

  return true;
}

/**
 * Get all the assets on the
 * specified project tree node
 *
 * @param node Tree node
 *
 * @returns The assets on the node
 */
Vector<AssetHandle>
ProjectManager::GetNodeAssets(Ref<ProjectTree::TreeNode> node)
{
  /* Check if directory exists */
  if (!node->dir.Exists())
  {
    Logger::Error(
        "ProjectManager::GetNodeAssets: Node directory doesn't exist: {}",
        node->dir.name);
    return Vector<AssetHandle>();
  }

  /* Check if directory is valid */
  if (!node->dir.IsValid())
  {
    Logger::Error(
        "ProjectManager::GetNodeAssets: Node directory is not valid: {}",
        node->dir.name);
    return Vector<AssetHandle>();
  }

  const Vector<AssetHandle> assets = node->assets;

  return assets;
}

ProjectManager *ProjectManager::GetInstance()
{
  if (ProjectManager::m_instance == nullptr)
  {
    ProjectManager::m_instance = new ProjectManager();
  }

  return ProjectManager::m_instance;
}