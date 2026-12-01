<?php

/**
 * @file
 * Theme creation tools for Theme Setup Builder.
 */

/**
 * Builds the theme creation form.
 */
function theme_setup_builder_theme_form($form, &$form_state) {
  $form['description'] = array(
    '#markup' => '<p>' . t('Create a new theme or sub-theme in the themes directory. This tool is intended for development environments only.') . '</p>',
  );

  $form['name'] = array(
    '#type' => 'textfield',
    '#title' => t('Theme name'),
    '#required' => TRUE,
    '#maxlength' => 128,
  );

  $form['machine_name'] = array(
    '#type' => 'machine_name',
    '#maxlength' => 64,
    '#machine_name' => array(
      'source' => array('name'),
      'exists' => 'theme_setup_builder_theme_exists',
    ),
  );

  $form['description_text'] = array(
    '#type' => 'textfield',
    '#title' => t('Description'),
    '#maxlength' => 255,
  );

  $options = array('' => t('No base theme'));
  foreach (list_themes() as $name => $theme) {
    $options[$name] = $theme->info['name'];
  }

  $form['base_theme'] = array(
    '#type' => 'select',
    '#title' => t('Base theme'),
    '#options' => $options,
    '#default_value' => '',
  );

  $form['files'] = array(
    '#type' => 'checkboxes',
    '#title' => t('Theme files'),
    '#options' => array(
      'css' => t('Stylesheet (CSS)'),
      'js' => t('JavaScript file'),
      'template' => 'template.php',
      'settings' => 'theme-settings.php',
      'config' => t('Configuration directory (config)'),
    ),
    '#default_value' => array('css'),
    '#description' => t('A stylesheet is required for sub-themes to inherit their base theme stylesheets.'),
  );

  $library_available = (bool) theme_setup_builder_theme_setup_files();
  $form['theme_setup'] = array(
    '#type' => 'checkbox',
    '#title' => t('Include Theme Setup library'),
    '#default_value' => FALSE,
    '#disabled' => !$library_available,
    '#description' => $library_available
      ? t('Include the Theme Setup library, sample configuration and content, and its default grouped settings form. See the <a href="@wiki">Theme Setup documentation</a> to customize the available options.', array('@wiki' => 'https://github.com/backdrop-contrib/theme_setup/wiki'))
      : t('Install <a href="@project">Theme Setup</a> using Project Installer to enable this option. The theme does not need to be enabled.', array('@project' => 'https://backdropcms.org/project/theme_setup')),
  );

  $form['actions'] = array('#type' => 'actions');
  $form['actions']['submit'] = array(
    '#type' => 'submit',
    '#value' => t('Create theme'),
  );

  return $form;
}

/**
 * Checks whether a project name is already in use.
 */
function theme_setup_builder_theme_exists($name) {
  $themes = list_themes();
  $modules = system_rebuild_module_data();
  $directory = BACKDROP_ROOT . '/themes/' . $name;
  return isset($themes[$name]) || isset($modules[$name]) || file_exists($directory) || is_link($directory);
}

/**
 * Returns the required local Theme Setup library files, if available.
 */
function theme_setup_builder_theme_setup_files() {
  $themes = list_themes();
  if (!isset($themes['theme_setup'])) {
    return array();
  }

  $path = backdrop_get_path('theme', 'theme_setup');
  if (!$path || !is_dir(BACKDROP_ROOT . '/' . $path . '/settings-content') || is_link(BACKDROP_ROOT . '/' . $path . '/settings-content')) {
    return array();
  }

  $files = array();
  foreach (array('theme-setup.inc', 'theme-setup-form.inc') as $filename) {
    $source = BACKDROP_ROOT . '/' . $path . '/includes/' . $filename;
    if (!is_file($source) || !is_readable($source)) {
      return array();
    }
    $files[$filename] = $source;
  }
  return $files;
}

/**
 * Copies the local sample data tree, including empty directories.
 */
function theme_setup_builder_copy_settings_content($source, $destination) {
  if (!is_dir($source) || is_link($source)) {
    return FALSE;
  }

  try {
    foreach (new DirectoryIterator($source) as $entry) {
      if ($entry->isDot()) {
        continue;
      }
      $name = $entry->getFilename();
      // Do not copy hidden configuration files or follow symbolic links.
      if ($entry->isLink()) {
        return FALSE;
      }
      if ($name[0] === '.' && $name !== '.gitkeep') {
        continue;
      }
      $target = $destination . '/' . $name;
      if ($entry->isDir()) {
        if (!@backdrop_mkdir($target) || !theme_setup_builder_copy_settings_content($entry->getPathname(), $target)) {
          return FALSE;
        }
      }
      else {
        $parts = explode('.', strtolower($name));
        array_shift($parts);
        if (!$entry->isFile() || array_intersect($parts, file_unsafe_extensions()) || file_unmanaged_copy($entry->getPathname(), $target, FILE_EXISTS_ERROR) === FALSE) {
          return FALSE;
        }
      }
    }
  }
  catch (UnexpectedValueException $e) {
    return FALSE;
  }
  return TRUE;
}

/**
 * Validates the theme creation form.
 */
function theme_setup_builder_theme_form_validate($form, &$form_state) {
  $values = $form_state['values'];

  if (!preg_match('/^[a-z][a-z0-9_]*$/D', $values['machine_name'])) {
    form_set_error('machine_name', t('The machine name must start with a lowercase letter and contain only lowercase letters, numbers and underscores.'));
  }

  // Keep user-provided values on a single quoted line in the .info file.
  foreach (array('name', 'description_text') as $key) {
    $value = $values[$key];
    if (preg_match('/[\x00-\x1F\x7F"\\\\]/', $value)) {
      form_set_error($key, t('Double quotes, backslashes and control characters are not allowed.'));
    }
  }

  if ($values['base_theme'] !== '' && empty($values['files']['css'])) {
    form_set_error('files', t('Select a stylesheet when creating a sub-theme.'));
  }

  if (!empty($values['theme_setup']) && !theme_setup_builder_theme_setup_files()) {
    form_set_error('theme_setup', t('The required Theme Setup library files are not available.'));
  }
}

/**
 * Creates the selected theme files without overwriting an existing project.
 */
function theme_setup_builder_theme_form_submit($form, &$form_state) {
  $values = $form_state['values'];
  $name = $values['machine_name'];
  $root = BACKDROP_ROOT . '/themes';
  $directory = $root . '/' . $name;

  $library_files = array();
  if (!empty($values['theme_setup'])) {
    $library_files = theme_setup_builder_theme_setup_files();
    if (!$library_files) {
      backdrop_set_message(t('The required Theme Setup library files are not available.'), 'error');
      return;
    }
  }

  // Require a new directory and never modify permissions on existing projects.
  if (!file_prepare_directory($root, 0) || is_link($root) || !@backdrop_mkdir($directory)) {
    backdrop_set_message(t('Unable to create the theme directory. Make sure the themes directory is writable and the project does not already exist.'), 'error');
    return;
  }

  $info = "type = theme\n";
  $info .= 'name = "' . $values['name'] . "\"\n";
  $info .= 'description = "' . $values['description_text'] . "\"\n";
  $info .= "backdrop = 1.x\n";

  if ($values['base_theme'] !== '') {
    $info .= 'base theme = ' . $values['base_theme'] . "\n";
  }

  $files = array();
  $directories = array();
  if (!empty($values['files']['css'])) {
    $directories[] = 'css';
    $files['css/' . $name . '.css'] = "/* Theme styles. */\n";
    $info .= 'stylesheets[all][] = css/' . $name . ".css\n";
  }
  if (!empty($values['files']['js'])) {
    $directories[] = 'js';
    $files['js/' . $name . '.js'] = "/* Theme scripts. */\n";
    $info .= 'scripts[] = js/' . $name . ".js\n";
  }
  if (!empty($values['files']['template'])) {
    $files['template.php'] = "<?php\n\n/**\n * @file\n * Theme preprocess functions and overrides.\n */\n";
  }
  if ($library_files) {
    $directories[] = 'includes';
    $directories[] = 'settings-content';
    $settings = <<<'PHP'
<?php

/**
 * @file
 * Theme settings.
 */

/**
 * Implements hook_form_FORM_ID_alter().
 */
function THEME_MACHINE_NAME_form_system_theme_settings_alter(&$form, &$form_state) {
  // Only configure the theme that owns these sample files.
  if ($form['theme']['#value'] !== 'THEME_MACHINE_NAME') {
    return;
  }

  require_once __DIR__ . '/includes/theme-setup-form.inc';

  // Customize the available options using the Theme Setup documentation:
  // https://github.com/backdrop-contrib/theme_setup/wiki
  theme_setup_form($form, $form_state, NULL, array(
    'grouped' => TRUE,
  ));
}
PHP;
    $files['theme-settings.php'] = str_replace('THEME_MACHINE_NAME', $name, $settings) . "\n";
  }
  elseif (!empty($values['files']['settings'])) {
    $files['theme-settings.php'] = "<?php\n\n/**\n * @file\n * Theme settings.\n */\n";
  }
  if (!empty($values['files']['config'])) {
    $directories[] = 'config';
  }

  // Declare a default setting so Backdrop exposes the theme settings page.
  if (isset($files['theme-settings.php'])) {
    $info .= 'settings[' . $name . "_enabled] = 1\n";
  }

  // Write the .info file last so an incomplete theme is not registered.
  $files[$name . '.info'] = $info;

  foreach ($directories as $folder) {
    $path = $directory . '/' . $folder;
    if (!@backdrop_mkdir($path)) {
      backdrop_set_message(t('Theme creation stopped. Review the incomplete directory @directory before trying again.', array('@directory' => 'themes/' . $name)), 'error');
      return;
    }
  }

  // Include development resources with every generated theme.
  if (file_unmanaged_copy(__DIR__ . '/DEVELOPMENT.md', $directory . '/DEVELOPMENT.md', FILE_EXISTS_ERROR) === FALSE) {
    backdrop_set_message(t('Theme creation stopped. Unable to copy DEVELOPMENT.md. Review the incomplete directory @directory before trying again.', array('@directory' => 'themes/' . $name)), 'error');
    return;
  }

  // Copy only the required library files before registering the new theme.
  foreach ($library_files as $filename => $source) {
    if (file_unmanaged_copy($source, $directory . '/includes/' . $filename, FILE_EXISTS_ERROR) === FALSE) {
      backdrop_set_message(t('Theme creation stopped. Unable to copy @file. Review the incomplete directory @directory before trying again.', array(
        '@file' => $filename,
        '@directory' => 'themes/' . $name,
      )), 'error');
      return;
    }
  }

  if ($library_files) {
    $source = dirname(dirname(reset($library_files))) . '/settings-content';
    if (!theme_setup_builder_copy_settings_content($source, $directory . '/settings-content')) {
      backdrop_set_message(t('Theme creation stopped. Unable to copy settings-content. Review the incomplete directory @directory before trying again.', array('@directory' => 'themes/' . $name)), 'error');
      return;
    }
  }

  foreach ($files as $filename => $data) {
    if (file_unmanaged_save_data($data, $directory . '/' . $filename, FILE_EXISTS_ERROR) === FALSE) {
      backdrop_set_message(t('Theme creation stopped. Review the incomplete directory @directory before trying again.', array('@directory' => 'themes/' . $name)), 'error');
      return;
    }
  }

  system_rebuild_theme_data();
  backdrop_set_message(t('Theme %name was created in @directory.', array('%name' => $values['name'], '@directory' => 'themes/' . $name)));
}
