<?php

/**
 * @file
 * Administration forms for Theme Setup Builder.
 */

/**
 * Builds the Content types export form.
 */
function theme_setup_builder_config_form($form, &$form_state) {

  backdrop_set_message(t('Theme Setup Builder is intended for development environments only and is not recommended for production websites. Exported files are stored in the public file system. Do not export sensitive content or configuration. Disable the module and remove exported files when they are no longer needed.'), 'warning', FALSE);

  $options = array();

  foreach (node_type_get_types() as $type => $info) {
    $options[$type] = $info->name;
  }

  return theme_setup_builder_export_form(
    $form,
    'content-types',
    t('Content types'),
    $options
  );
}

/**
 * Builds the Taxonomy export form.
 */
function theme_setup_builder_taxonomy_form($form, &$form_state) {
  $options = array();

  foreach (taxonomy_get_vocabularies() as $vocabulary) {
    $options[$vocabulary->machine_name] = $vocabulary->name;
  }

  return theme_setup_builder_export_form(
    $form,
    'taxonomy',
    t('Taxonomy vocabularies'),
    $options
  );
}

/**
 * Builds the Menus export form.
 */
function theme_setup_builder_menus_form($form, &$form_state) {
  return theme_setup_builder_export_form(
    $form,
    'menus',
    t('Menus'),
    menu_get_menus()
  );
}

/**
 * Builds a shared configuration export form.
 */
function theme_setup_builder_export_form($form, $section, $title, $options) {
  $form['description'] = array(
    '#markup' => '<p>' . t('Select configuration to export for your theme.') . '</p>',
  );

  $form['items'] = array(
    '#type' => 'checkboxes',
    '#title' => $title,
    '#options' => $options,
  );


  $form['items']['#description'] = '<span style="color: #175a91; font-weight: 600;">'
  . t('Select only custom or modified configurations required by your theme. Avoid exporting default configurations unless you have customized them.')
  . '</span>';

  // Store the section on the server-side form definition.
  $form['#export_section'] = $section;
  $form['#export_options'] = $options;

  $form['storage_notice'] = array(
    '#markup' => '<p>' . t('Exported files are stored in the public file system. Avoid exporting sensitive configuration on production sites.') . '</p>',
  );

  $form['actions'] = array(
    '#type' => 'actions',
  );

  $form['actions']['submit'] = array(
    '#type' => 'submit',
    '#value' => t('Export selected'),
    '#submit' => array('theme_setup_builder_config_submit'),
  );

  return $form;
}

/**
 * Handles configuration export for all Config sections.
 */
function theme_setup_builder_config_submit($form, &$form_state) {
  module_load_include('inc', 'theme_setup_builder', 'includes/theme_setup_builder.export');

  $sections = array(
    'content-types' => 'node.type.',
    'taxonomy' => 'taxonomy.vocabulary.',
    'menus' => 'menu.menu.',
    'image-styles' => 'image.style.',
    'text-formats' => 'filter.format.',
    'custom-blocks' => 'block.custom.',
    'views' => 'views.view.',
    'layouts' => 'layout.layout.',
  );

  $section = $form['#export_section'];

    $handlers = array(
    'fields' => 'theme_setup_builder_export_fields',
    'modules' => 'theme_setup_builder_export_modules',
    'menu-links' => 'theme_setup_builder_export_menu_links',
    'taxonomy-terms' => 'theme_setup_builder_export_taxonomy_terms',
    'content' => 'theme_setup_builder_export_content',
    );

    if (isset($handlers[$section])) {
    $handlers[$section]($form_state);
    return;
    }

  if (!isset($sections[$section])) {
    backdrop_set_message(t('Invalid configuration section.'), 'error');
    return;
  }

  $selected = array_filter($form_state['values']['items']);

  if (empty($selected)) {
    backdrop_set_message(t('Please select at least one item.'), 'warning');
    return;
  }

  $directory = 'public://theme_setup_builder/config';

  if (!file_prepare_directory($directory, FILE_CREATE_DIRECTORY)) {
    backdrop_set_message(t('Unable to prepare the export directory.'), 'error');
    return;
  }

  $prefix = $sections[$section];
  $available = $form['#export_options'];
  $exported = 0;

  foreach ($selected as $name) {
    // Only export items listed in the form.
    if (!isset($available[$name])) {
      continue;
    }

    $config_name = $prefix . $name;

    if (theme_setup_builder_export_config($config_name, $directory)) {
      $exported++;

        // Export editor settings associated with the text format.
        if ($section === 'text-formats') {
            $editor_config = 'editor.editor.' . $name;
            theme_setup_builder_export_config($editor_config, $directory);
        }
    }
  }

  backdrop_set_message(t('Exported @count of @total configuration items.', array(
    '@count' => $exported,
    '@total' => count($selected),
  )));
}

/**
 * Displays a Config secondary tab.
 */
function theme_setup_builder_config_tab_page($tab) {
  $forms = array(
    'content-types' => 'theme_setup_builder_config_form',
    'taxonomy' => 'theme_setup_builder_taxonomy_form',
    'menus' => 'theme_setup_builder_menus_form',
    'image-styles' => 'theme_setup_builder_image_styles_form',
    'text-formats' => 'theme_setup_builder_text_formats_form',
    'custom-blocks' => 'theme_setup_builder_custom_blocks_form',
    'views' => 'theme_setup_builder_views_form',
    'layouts' => 'theme_setup_builder_layouts_form',
  );

  if (isset($forms[$tab])) {
    return backdrop_get_form($forms[$tab]);
  }

  return MENU_NOT_FOUND;
}

/**
 * Displays the Settings Content tab.
 */
function theme_setup_builder_settings_content_page() {
  return array(
    '#markup' => '<p>' . t('Settings Content export tools will be added here.') . '</p>',
  );
}

/**
 * Displays a Settings Content secondary tab.
 */
function theme_setup_builder_settings_tab_page($tab) {
  switch ($tab) {
    case 'modules':
      return backdrop_get_form('theme_setup_builder_modules_form');

    case 'fields':
      return backdrop_get_form('theme_setup_builder_fields_form');

    case 'taxonomy-terms':
      return backdrop_get_form('theme_setup_builder_taxonomy_terms_form');

    case 'menu-links':
      return backdrop_get_form('theme_setup_builder_menu_links_form');

    case 'sample-content':
      return backdrop_get_form('theme_setup_builder_content_form');
  }

  return MENU_NOT_FOUND;
}

/**
 * Builds the Image styles export form.
 */
function theme_setup_builder_image_styles_form($form, &$form_state) {
  $options = array();

  foreach (image_styles() as $style_name => $style) {
    $options[$style_name] = $style['label'];
  }

  return theme_setup_builder_export_form(
    $form,
    'image-styles',
    t('Image styles'),
    $options
  );
}

/**
 * Builds the Text formats export form.
 */
function theme_setup_builder_text_formats_form($form, &$form_state) {
  $options = array();

  foreach (filter_formats() as $format_name => $format) {
    $options[$format_name] = $format->name;
  }

  return theme_setup_builder_export_form(
    $form,
    'text-formats',
    t('Text formats and editors'),
    $options
  );
}

/**
 * Builds the Custom blocks export form.
 */
function theme_setup_builder_custom_blocks_form($form, &$form_state) {
  $options = array();

  $configs = config_get_names_with_prefix('block.custom.');

  foreach ($configs as $config_name) {
    $name = substr($config_name, strlen('block.custom.'));
    $data = config($config_name)->getOriginal();

    $options[$name] = !empty($data['info']) ? $data['info'] : $name;
  }

  return theme_setup_builder_export_form(
    $form,
    'custom-blocks',
    t('Custom blocks'),
    $options
  );
}

/**
 * Builds the Views export form.
 */
function theme_setup_builder_views_form($form, &$form_state) {
  $options = array();

  $configs = config_get_names_with_prefix('views.view.');

  foreach ($configs as $config_name) {
    $name = substr($config_name, strlen('views.view.'));
    $data = config($config_name)->getOriginal();

    $options[$name] = !empty($data['name']) ? $data['name'] : $name;
  }

  return theme_setup_builder_export_form(
    $form,
    'views',
    t('Views'),
    $options
  );
}

/**
 * Builds the Layouts export form.
 */
function theme_setup_builder_layouts_form($form, &$form_state) {
  $options = array();

  $configs = config_get_names_with_prefix('layout.layout.');

  foreach ($configs as $config_name) {
    $name = substr($config_name, strlen('layout.layout.'));
    $data = config($config_name)->getOriginal();

    $options[$name] = !empty($data['title']) ? $data['title'] : $name;
  }

  return theme_setup_builder_export_form(
    $form,
    'layouts',
    t('Layouts'),
    $options
  );
}

/**
 * Builds the Fields overview form.
 */
function theme_setup_builder_fields_form($form, &$form_state) {
  $instances = field_info_instances();
  $bundles = field_info_bundles();

  $form['description'] = array(
    '#markup' => '<p>' . t('Select fields to export for your theme.') . '</p>',
  );

 $form['#tree'] = TRUE;

  foreach ($instances as $entity_type => $entity_bundles) {
    // Remove bundles that have no field instances.
    $entity_bundles = array_filter($entity_bundles);

    // Do not display an entity type if it has no fields.
    if (empty($entity_bundles)) {
      continue;
    }

    $form[$entity_type] = array(
      '#type' => 'fieldset',
      '#title' => check_plain($entity_type),
      '#collapsible' => TRUE,
      '#collapsed' => TRUE,
    );

    foreach ($entity_bundles as $bundle_name => $bundle_instances) {
      if (empty($bundle_instances)) {
        continue;
      }

      $bundle_label = $bundle_name;

      if (!empty($bundles[$entity_type][$bundle_name]['label'])) {
        $bundle_label = $bundles[$entity_type][$bundle_name]['label'];
      }

      $options = array();

        foreach ($bundle_instances as $field_name => $instance) {
         $label = !empty($instance['label'])
            ? $instance['label']
            : $field_name;

         $field = field_info_field($field_name);

         $type = !empty($field['type'])
            ? $field['type']
            : 'unknown';

         $module = !empty($field['module'])
            ? $field['module']
            : 'unknown';

         $options[$field_name] = $label
            . ' (' . $field_name . ')'
            . ' — ' . $type
            . ' / ' . $module;
        }

      if (empty($options)) {
        continue;
      }

      $form[$entity_type][$bundle_name] = array(
        '#type' => 'fieldset',
        '#title' => check_plain($bundle_label),
        '#collapsible' => TRUE,
        '#collapsed' => TRUE,
      );

      $form[$entity_type][$bundle_name]['fields'] = array(
        '#type' => 'checkboxes',
        '#options' => $options,
      );
    }
  }

    $form['#export_section'] = 'fields';

    $form['actions'] = array(
    '#type' => 'actions',
    );

    $form['actions']['submit'] = array(
    '#type' => 'submit',
    '#value' => t('Export selected'),
    '#submit' => array('theme_setup_builder_config_submit'),
    );

  return $form;
}

/**
 * Builds the modules export form.
 */
function theme_setup_builder_modules_form($form, &$form_state) {
  $form['#export_section'] = 'modules';

  $form['description'] = array(
    '#markup' => '<p><strong>' . t('Select only modules that are required by your theme or its sample content. Enabling unnecessary modules may increase resource usage and add unwanted dependencies.') . '</strong></p>',
  );

  $modules = module_list(TRUE, FALSE, TRUE);
  $options = array();

  foreach ($modules as $name => $module) {
    $label = !empty($module->info['name'])
      ? $module->info['name']
      : $name;

    $options[$name] = $label . ' (' . $name . ')';
  }

  natcasesort($options);

  $form['modules'] = array(
    '#type' => 'checkboxes',
    '#title' => t('Required modules'),
    '#options' => $options,
    '#description' => t('If your theme does not require any modules, leave all options unchecked and export an empty modules.json file.'),
  );

  $form['actions'] = array(
    '#type' => 'actions',
  );

  $form['actions']['submit'] = array(
    '#type' => 'submit',
    '#value' => t('Export modules'),
    '#submit' => array('theme_setup_builder_config_submit'),
  );

  return $form;
}

/**
 * Builds the menu links export form.
 */
function theme_setup_builder_menu_links_form($form, &$form_state) {
  $form['#export_section'] = 'menu-links';
  $form['#tree'] = TRUE;

  $form['description'] = array(
    '#markup' => '<p>' . t('Select the menu links to include with your theme setup.') . '</p>',
  );

  $menus = menu_get_menus();

  foreach ($menus as $menu_name => $menu_title) {
    $tree = menu_tree_all_data($menu_name);

    if (empty($tree)) {
      continue;
    }

    $options = array();
    theme_setup_builder_collect_menu_links($tree, $options);

    if (empty($options)) {
      continue;
    }

    $form['menus'][$menu_name] = array(
      '#type' => 'fieldset',
      '#title' => check_plain($menu_title),
      '#collapsible' => TRUE,
      '#collapsed' => TRUE,
    );

    $form['menus'][$menu_name]['links'] = array(
      '#type' => 'checkboxes',
      '#options' => $options,
    );
  }

  $form['actions'] = array(
    '#type' => 'actions',
  );

  $form['actions']['submit'] = array(
    '#type' => 'submit',
    '#value' => t('Export selected'),
    '#submit' => array('theme_setup_builder_config_submit'),
  );

  return $form;
}

/**
 * Collects menu links recursively for the export form.
 */
function theme_setup_builder_collect_menu_links(array $tree, array &$options, $depth = 0) {
  foreach ($tree as $item) {
    if (empty($item['link']['mlid'])) {
      continue;
    }

    $link = $item['link'];
    $prefix = str_repeat('— ', $depth);

    $options[$link['mlid']] = $prefix . $link['link_title'];

    if (!empty($item['below'])) {
      theme_setup_builder_collect_menu_links(
        $item['below'],
        $options,
        $depth + 1
      );
    }
  }
}

/**
 * Builds the taxonomy terms export form.
 */
function theme_setup_builder_taxonomy_terms_form($form, &$form_state) {
  $form['#export_section'] = 'taxonomy-terms';
  $form['#tree'] = TRUE;

  $form['description'] = array(
   '#markup' => '<p>' . t('Select the taxonomy terms to include with your theme setup. When selecting child terms, include their parent terms unless they already exist on the target website. Only one parent per term is supported.') . '</p>',
  );

  $vocabularies = taxonomy_get_vocabularies();

  foreach ($vocabularies as $vocabulary) {
    $terms = taxonomy_get_tree($vocabulary->machine_name);

    if (empty($terms)) {
      continue;
    }

    $options = array();

    foreach ($terms as $term) {
      $prefix = str_repeat('— ', $term->depth);
      $options[$term->tid] = $prefix . $term->name;
    }

    $form['vocabularies'][$vocabulary->machine_name] = array(
      '#type' => 'fieldset',
      '#title' => check_plain($vocabulary->name),
      '#collapsible' => TRUE,
      '#collapsed' => TRUE,
    );

    $form['vocabularies'][$vocabulary->machine_name]['terms'] = array(
      '#type' => 'checkboxes',
      '#options' => $options,
    );
  }

  $form['actions'] = array(
    '#type' => 'actions',
  );

  $form['actions']['submit'] = array(
    '#type' => 'submit',
    '#value' => t('Export selected'),
    '#submit' => array('theme_setup_builder_config_submit'),
  );

  return $form;
}

/**
 * Builds the sample content export form.
 */
function theme_setup_builder_content_form($form, &$form_state) {
  $form['#export_section'] = 'content';
  $form['#tree'] = TRUE;

  $form['description'] = array(
    '#markup' => '<p>' . t('Select only the content that should be included as sample content with your theme.') . '</p>',
  );

  $types = node_type_get_types();

  // Load only the properties required by the export form.
  $query = db_select('node', 'n');
  $query->fields('n', array('nid', 'title', 'type'));

  $result = $query->execute();

  // Group content options by content type.
  $content_options = array();

  foreach ($result as $node) {
    $content_options[$node->type][$node->nid] = $node->title;
  }

  foreach ($types as $type_name => $type) {
    if (empty($content_options[$type_name])) {
      continue;
    }

    $options = $content_options[$type_name];
    asort($options);

    $form['types'][$type_name] = array(
      '#type' => 'fieldset',
      '#title' => check_plain($type->name),
      '#collapsible' => TRUE,
      '#collapsed' => TRUE,
    );

    $form['types'][$type_name]['nodes'] = array(
      '#type' => 'checkboxes',
      '#options' => $options,
    );
  }

  $form['actions'] = array(
    '#type' => 'actions',
  );

  $form['actions']['submit'] = array(
    '#type' => 'submit',
    '#value' => t('Export selected'),
    '#submit' => array('theme_setup_builder_config_submit'),
  );

  return $form;
}
